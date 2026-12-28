"""Rig original Blender mesh islands and render the three review poses."""
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector


output = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
pack = bpy.data.objects["outrigger_pack"]
feet = bpy.data.objects["outrigger_feet"]
collection = pack.users_collection[0]
pack_world, feet_world = pack.matrix_world.copy(), feet.matrix_world.copy()


def place(obj, parent, matrix):
    obj.parent = parent
    obj.matrix_parent_inverse = Matrix.Identity(4)
    obj.matrix_basis = parent.matrix_world.inverted() @ matrix
    bpy.context.view_layer.update()


def dummy(name, parent, position):
    obj = bpy.data.objects.new(name, None)
    collection.objects.link(obj)
    obj.empty_display_type = 'CUBE'
    obj.empty_display_size = .09
    place(obj, parent, Matrix.Translation(position))
    return obj


def split(original, suffix, parent, matrix, positive):
    obj = original.copy()
    obj.data = original.data.copy()
    obj.name = f"{original.name}_{suffix}"
    collection.objects.link(obj)
    mesh = obj.data
    # Corner normals must survive the topology edit, including sharp seams.
    saved = mesh.attributes.new("outrigger_source_normal", 'FLOAT_VECTOR', 'CORNER')
    for stored, normal in zip(saved.data, mesh.corner_normals):
        stored.vector = normal.vector
    bm = bmesh.new()
    bm.from_mesh(mesh)
    vertices = list(bm.verts)
    islands = {}
    links = {}
    for v in vertices:
        key = tuple(round(x, 5) for x in v.co)
        islands.setdefault(key, []).append(v)
        links.setdefault(key, set())
    for edge in bm.edges:
        a, b = (tuple(round(x, 5) for x in v.co) for v in edge.verts)
        links[a].add(b)
        links[b].add(a)
    remaining = set(islands)
    discard = []
    while remaining:
        key = remaining.pop()
        group, stack = [key], [key]
        while stack:
            adjacent = links[stack.pop()] & remaining
            remaining.difference_update(adjacent)
            group.extend(adjacent)
            stack.extend(adjacent)
        if (sum((matrix @ Vector(point)).x for point in group) > 0) != positive:
            discard.extend(v for point in group for v in islands[point])
    bmesh.ops.delete(bm, geom=discard, context='VERTS')
    bm.to_mesh(mesh)
    bm.free()
    saved = mesh.attributes["outrigger_source_normal"]
    mesh.normals_split_custom_set([value.vector.copy() for value in saved.data])
    mesh.attributes.remove(saved)
    place(obj, parent, matrix)
    return obj


base = dummy("outrigger_base", pack.parent, pack_world.translation)
slides, jacks = [], []
for side, suffix in enumerate(("l", "r")):
    # Measured center and upper end of each original piston in scene space.
    pivot = Vector((-1.14575 if side == 0 else 1.15255, -3.38305, .02355))
    slide = dummy("outrigger_slide_" + suffix, base, pivot)
    jack = dummy("outrigger_jack_" + suffix, slide, pivot)
    slides.append(slide)
    jacks.append(jack)
    split(pack, suffix, slide, pack_world, bool(side))
    split(feet, suffix, jack, feet_world, bool(side))
for obj in (feet, pack):
    bpy.data.objects.remove(obj, do_unlink=True)
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            area.spaces.active.shading.type = 'MATERIAL'
bpy.ops.wm.save_as_mainfile(filepath=str(output / "ladder.blend"))

scene = bpy.context.scene
cam = bpy.data.objects.new("Review camera", bpy.data.cameras.new("Review camera"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 5.2
direction = Vector((1, .65, -.25)).normalized()
cam.location = Vector((.15, -3.38, -.16)) + direction * 15
cam.rotation_euler = (-direction).to_track_quat('-Z', 'Y').to_euler()
scene.render.engine = 'BLENDER_WORKBENCH'
scene.render.resolution_x = 1400
scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
shading = scene.display.shading
shading.light = 'STUDIO'
shading.color_type = 'TEXTURE'
shading.show_cavity = True
shading.cavity_type = 'BOTH'
for obj in scene.objects:
    if '.firela_col.' in obj.name:
        obj.hide_render = True

slide_rest = [o.location.copy() for o in slides]
jack_rest = [o.location.copy() for o in jacks]
for label, slide_dist, jack_dist in (
        ("retraidos", 0, 0), ("parciales", .43, 0), ("desplegados", .72, .42)):
    for i in range(2):
        slides[i].location = slide_rest[i] + Vector(((-1 if i == 0 else 1) * slide_dist, 0, 0))
        jacks[i].location = jack_rest[i] + Vector((0, 0, -jack_dist))
    bpy.context.view_layer.update()
    scene.render.filepath = str(output / f"estabilizadores-{label}.png")
    bpy.ops.render.render(write_still=True)
