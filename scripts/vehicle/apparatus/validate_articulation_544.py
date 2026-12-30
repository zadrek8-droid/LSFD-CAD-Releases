"""Validate the staged Firela using an independent DragonFF read in Blender."""
import os
from pathlib import Path
import sys

from mathutils import Matrix, Vector

sys.path.insert(0, os.environ["DRAGONFF_PARENT"])
from dragonff.gtaLib import dff

sys.path.insert(0, str(Path(__file__).parent))
from rw import chunks


def read(directory):
    path = directory / "firela.dff"
    result = dff.dff()
    result.load_file(str(path))
    clump, = result.clumps
    root, = chunks(path.read_bytes())
    return clump, chunks(root[2])


def matrices(clump, yaw=0):
    result = []
    for frame in clump.frame_list:
        matrix = Matrix(frame.rotation_matrix).transposed().to_4x4()
        matrix.translation = frame.position
        if frame.name == "tiller_kingpin":
            matrix = matrix @ Matrix.Rotation(yaw, 4, "Z")
        result.append(matrix if frame.parent < 0 else result[frame.parent] @ matrix)
    return result


def equal(a, b):
    return max(abs(x-y) for row_a, row_b in zip(a,b) for x,y in zip(row_a,row_b)) < 1e-4


source, staged = map(Path, sys.argv[sys.argv.index("--")+1:])
old, old_chunks = read(source)
new, new_chunks = read(staged)
assert old_chunks[:1] == new_chunks[:1]
assert old_chunks[2] == new_chunks[2]  # All geometry, materials and geometry plugins.
assert [c.data for c in old.collisions] == [c.data for c in new.collisions]
assert (source / "firela.txd").read_bytes() == (staged / "firela.txd").read_bytes()
before, after, turned = matrices(old), matrices(new), matrices(new, .4)
assert len(before) == len(after)
assert len(old.atomic_list) == len(new.atomic_list)
for a, b in zip(old.atomic_list, new.atomic_list):
    assert a.geometry == b.geometry and equal(before[a.frame], after[b.frame])

names = {frame.name: i for i, frame in enumerate(new.frame_list)}
pivot = names["tiller_kingpin"]
assert (after[pivot].translation - turned[pivot].translation).length < 1e-6
delta = turned[pivot] @ after[pivot].inverted()
for name in ("tiller_body", "tiller_door_l", "x_wheel_lr", "x_wheel_rr",
             "ladder_rotation", "ladder_elevation", "ladder_slide_02", "frame_2",
             "outrigger_base", "outrigger_slide_l", "outrigger_slide_r",
             "outrigger_jack_l", "outrigger_jack_r", "ladder_control"):
    index = names[name]
    assert equal(delta @ after[index], turned[index]), name
for name in ("chassis", "wheel_lf_dummy", "wheel_rf_dummy", "wheel_lb_dummy",
             "wheel_rb_dummy"):
    index = names[name]
    assert equal(after[index], turned[index]), name
slide = new.frame_list[names["outrigger_slide_l"]]
support_point = Vector(slide.position) + Vector((-.5,0,.6))
for name, point in (("ladder_rotation", (-1.032806,-.134402,.902970)),
                    ("outrigger_base", support_point)):
    index = names[name]
    rigid = after[index] @ Vector(point)
    articulated = turned[index] @ Vector(point)
    assert (delta @ rigid - articulated).length < 1e-4
    assert (rigid - articulated).length > .1
print(f"DragonFF verified {len(after)} frames, {len(new.atomic_list)} atomics, "
      "mechanism transforms, fixture interaction points and unchanged collision/texture data")
