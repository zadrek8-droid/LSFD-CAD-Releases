"""Check the existing Firela rig against its DFF and render the ASI's five poses."""
from pathlib import Path
import re
from struct import iter_unpack
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from rw import chunks

model, output = map(Path, sys.argv[sys.argv.index("--") + 1:])
output.mkdir(parents=True, exist_ok=True)
source = Path(__file__).resolve().parents[3] / "client/apparatus/outrigger_544.h"
code = source.read_text(encoding="utf-8")
slide, jack = (float(re.search(rf"{part}Travel = (\d*\.\d+)f", code)[1])
               for part in ("slide", "jack"))

clump, = chunks(model.read_bytes())
_, frame_list, geometry_list, *atomics = chunks(clump[2])
header, *extensions = chunks(frame_list[2])
names = [next((data.decode().strip("\0") for kind, _, data in chunks(ext[2])
               if kind == 0x253f2fe), "") for ext in extensions]
rows = list(iter_unpack("<12fii", header[2][4:]))
indices = {name: i for i, name in enumerate(names) if name}
parents = [row[-2] for row in rows]
local = [
    Matrix((row[0:3], row[3:6], row[6:9])).transposed().to_4x4()
    for row in rows
]
world = []
for i, (matrix, row, parent) in enumerate(zip(local, rows, parents)):
    assert parent < i
    matrix.translation = row[9:12]
    world.append(world[parent] @ matrix if parent >= 0 else matrix.copy())

bpy.context.view_layer.update()
base = bpy.data.objects["outrigger_base"]
assert base.parent.name == names[parents[indices[base.name]]] == "tiller_body"
root = bpy.data.objects["firela"]
# Compute the conversion independently from the two root frames.
to_blend = root.matrix_world @ world[indices[root.name]].inverted()
assert ((to_blend @ world[indices[base.name]]).translation - base.matrix_world.translation).length < .002

bound_meshes = {names[frame]: geometry for kind,_,data in atomics if kind == 20
                for frame, geometry, *_ in iter_unpack("<4I", chunks(data)[0][2])}
geometries = chunks(geometry_list[2])[1:]


def positions(name):
    geo = geometries[bound_meshes[name]]
    data = chunks(geo[2])[0][2]
    fmt, triangles, vertices, morphs = next(iter_unpack("<4I", data[:16]))
    assert fmt == 0x10076 and morphs == 1
    start = 16 + 8*vertices + 8*triangles + 24
    return [world[indices[name]] @ Vector(v)
            for v in iter_unpack("<3f", data[start:start+12*vertices])]


mechanisms = []
for side, sign in (("l", -1), ("r", 1)):
    arm = bpy.data.objects[f"outrigger_slide_{side}"]
    piston = bpy.data.objects[f"outrigger_jack_{side}"]
    for obj, parent, axis in ((arm, base, Vector((sign, 0, 0))),
                              (piston, arm, Vector((0, 0, -1)))):
        i = indices[obj.name]
        assert obj.parent == parent and names[parents[i]] == parent.name
        assert obj.empty_display_type == 'CUBE'
        assert (obj.matrix_world.translation - (to_blend @ world[i]).translation).length < .002
        assert all(abs(s - 1.0) < .0001 for s in world[i].to_scale())
        outward = (to_blend @ world[i]).to_3x3() @ axis
        assert (outward - obj.matrix_world.to_3x3() @ axis).length < .0001
        # The ASI adds the mechanism's authored axis to its rest position
        # in parent space. Map that into the counterpart Blender parent.
        parent_delta = obj.parent.matrix_world.to_3x3().inverted() @ outward
        mechanisms.append((obj, obj.matrix_basis.copy(), parent_delta, axis.z != 0))
    arm_name, shoe_name = f"outrigger_arm_{side}", f"outrigger_shoe_{side}"
    assert names[parents[indices[arm_name]]] == arm.name
    assert names[parents[indices[shoe_name]]] == piston.name
    arm_points, shoe_points = positions(arm_name), positions(shoe_name)
    pivot = world[indices[arm.name]].translation
    horizontal = abs(pivot.x - min(arm_points,key=lambda v: sign*v.x).x) - slide
    housing_bottom = min(v.z for v in arm_points)
    remaining_rod = max(v.z for v in shoe_points) - jack - housing_bottom
    assert horizontal > .3 and remaining_rod > .06
    print(f"{side}: horizontal engagement {horizontal:.3f} m, piston overlap {remaining_rod:.3f} m")

scene = bpy.context.scene
cam = bpy.data.objects.new("Review camera", bpy.data.cameras.new("Review camera"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 5.2
direction = Vector((1, .65, -.25)).normalized()
center = (mechanisms[0][0].matrix_world.translation + mechanisms[2][0].matrix_world.translation) / 2
cam.location = center - Vector((-.15, 0, .18)) + direction * 15
cam.rotation_euler = (-direction).to_track_quat('-Z', 'Y').to_euler()
scene.render.engine = 'BLENDER_WORKBENCH'
scene.render.resolution_x = 1400
scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.display.shading.color_type = 'TEXTURE'
scene.display.shading.show_cavity = True
scene.display.shading.cavity_type = 'BOTH'
for obj in scene.objects:
    if '.firela_col.' in obj.name:
        obj.hide_render = True

for percentage in (0, 25, 50, 75, 100):
    distance = (slide + jack) * percentage / 100
    slide_offset, jack_offset = min(distance, slide), max(0, distance - slide)
    for obj, rest, direction, vertical in mechanisms:
        obj.matrix_basis = rest.copy()
        obj.location = rest.translation + direction * (jack_offset if vertical else slide_offset)
    bpy.context.view_layer.update()
    scene.render.filepath = str(output / f"estabilizadores-{percentage:03d}.png")
    bpy.ops.render.render(write_still=True)
