"""Stage the Firela hierarchy with Blender and preserve non-frame DFF data.

Run in Blender with -- <original directory> <staging directory>.
"""
import shutil
import sys
from pathlib import Path
from struct import iter_unpack, pack, unpack_from

import bpy
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).parent))
from rw import chunks, join


PIVOT = "tiller_kingpin"
AERIAL = {"ladder", "ladder_rotation", "ladder_pedestal"}
REAR_LAMPS = {"brakelight_l", "leds_001", "glass_leds_002",
              "glass_leds_002_v002", "glass_leds_002_v003", "glass_leds_003"}


def move(name, parent, y):
    return name in AERIAL or (parent == "firela" and y < -2.4 and
        (name in REAR_LAMPS or name.startswith(("siren", "turnl_", "breakl_", "revl_"))))


def payload(chunk, data):
    return (*chunk[:2], data)


def stage_dff(source, target):
    root, = chunks(source.read_bytes())
    header, frames, geometries, *rest = chunks(root[2])
    frame_header, *extensions = chunks(frames[2])
    rows = list(iter_unpack("<12fii", frame_header[2][4:]))
    assert len(rows) == len(extensions)
    names = []
    for extension in extensions:
        plugins = chunks(extension[2])
        assert all(kind == 0x253F2FE for kind, _, _ in plugins), "Unexpected frame plugin"
        names.append(next((data.split(b"\0")[0].decode("ascii")
                           for _, _, data in plugins), ""))
    hinge = names.index(PIVOT)
    parents = [row[12] for row in rows]
    local = [Matrix((row[:3], row[3:6], row[6:9])).transposed().to_4x4() for row in rows]
    world = []
    for transform, row in zip(local, rows):
        transform.translation = row[9:12]
        parent = row[12]
        assert -1 <= parent < len(world)
        world.append(transform if parent < 0 else world[parent] @ transform)
    inverse = world[hinge].inverted()
    moved = []
    for i, parent in enumerate(parents):
        if parent >= 0 and move(names[i], names[parent], world[i].translation.y):
            parents[i] = hinge
            local[i] = inverse @ world[i]
            moved.append(i)
    assert AERIAL <= {names[i] for i in moved}
    order = []
    seen = set()
    for index in range(len(rows)):
        ancestry = []
        while index >= 0 and index not in seen:
            ancestry.append(index)
            index = parents[index]
        order.extend(reversed(ancestry))
        seen.update(ancestry)
    remap = {old: new for new, old in enumerate(order)}
    data = pack("<I", len(rows))
    for index in order:
        old = rows[index]
        if index in moved:
            axes = local[index].to_3x3().transposed()
            old = (*[value for axis in axes for value in axis], *local[index].translation,
                   old[12], old[13])
        data += pack("<12fii", *old[:12], remap.get(parents[index], -1), old[13])
    for i, item in enumerate(rest):
        if item[0] == 20:
            atomic, *plugins = chunks(item[2])
            index, = unpack_from("<I", atomic[2])
            rest[i] = payload(item, join([payload(atomic, pack("<I", remap[index]) +
                                                  atomic[2][4:]), *plugins]))
    new_frames = payload(frames, join([payload(frame_header, data),
                                       *(extensions[i] for i in order)]))
    target.write_bytes(join([payload(root, join([header, new_frames, geometries, *rest]))]))
    print("DFF frames moved:", ", ".join(names[i] for i in moved))


def stage_blend(source, target):
    bpy.ops.wm.open_mainfile(filepath=str(source))
    hinge = bpy.context.scene.objects[PIVOT]
    moved = []
    for obj in bpy.context.scene.objects:
        if obj.parent and move(obj.name, obj.parent.name, obj.matrix_world.translation.y):
            moved.append((obj, obj.matrix_world.copy()))
    assert AERIAL <= {obj.name for obj, _ in moved}
    for obj, world in moved:
        obj.parent = hinge
        obj.matrix_world = world
    bpy.context.view_layer.update()
    for obj, world in moved:
        assert max(abs(a-b) for row_a, row_b in zip(obj.matrix_world, world)
                   for a, b in zip(row_a, row_b)) < 1e-4, obj.name
    bpy.ops.wm.save_as_mainfile(filepath=str(target))


if __name__ == "__main__":
    source, target = (Path(path).resolve() for path in sys.argv[sys.argv.index("--")+1:])
    assert source != target
    target.mkdir(parents=True, exist_ok=True)
    stage_dff(source / "firela.dff", target / "firela.dff")
    stage_blend(source / "ladder.blend", target / "ladder.blend")
    shutil.copyfile(source / "firela.txd", target / "firela.txd")
