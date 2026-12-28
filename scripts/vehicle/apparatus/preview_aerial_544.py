"""Render four review poses in memory with Blender. The source scene is read-only."""
from math import radians
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
names = ("ladder_rotation", "ladder_elevation", "ladder_slide_02", "frame_2")
turn, lift, middle, tip = (bpy.data.objects[name] for name in names)
bpy.context.view_layer.update()
rest = [obj.matrix_basis.copy() for obj in (turn, lift, middle, tip)]
for obj in (turn, lift, middle, tip):
    for driver in obj.animation_data.drivers:
        driver.mute = True
scene = bpy.context.scene
cam = bpy.data.objects.new("Review camera", bpy.data.cameras.new("Review camera"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type = 'ORTHO'
scene.render.engine = 'BLENDER_WORKBENCH'
scene.render.resolution_x = 1600
scene.render.resolution_y = 1000
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
shading = scene.display.shading
shading.light = 'STUDIO'
shading.color_type = 'MATERIAL'
shading.show_shadows = True
shading.show_cavity = True
shading.cavity_type = 'BOTH'
shading.background_type = 'WORLD'
scene.world.color = (.13, .15, .19)
visible = [obj for obj in scene.objects if obj.type == 'MESH' and obj.visible_get() and not obj.hide_render]
for name, yaw, angle, extension in (
    ('retraida', 0, 0, 0), ('elevada', 0, 48, 0),
    ('girada', 65, 30, 0), ('extendida', 35, 36, 1),
):
    turn.matrix_basis = rest[0] @ Matrix.Rotation(radians(-yaw), 4, 'Z')
    lift.matrix_basis = rest[1] @ Matrix.Rotation(radians(angle), 4, 'X')
    middle.matrix_basis = rest[2] @ Matrix.Translation((0, 5.15 * extension, 0))
    tip.matrix_basis = rest[3] @ Matrix.Translation((0, 5.32 * extension, 0))
    bpy.context.view_layer.update()
    assert abs((tip.matrix_basis.translation - rest[3].translation).length - 5.32*extension) < 1e-4
    direction = Vector((1, -.62, .46)).normalized()
    orientation = (-direction).to_track_quat('-Z', 'Y')
    to_camera = orientation.inverted()
    points = [to_camera @ (obj.matrix_world @ Vector(p)) for obj in visible for p in obj.bound_box]
    low = Vector(tuple(min(p[i] for p in points) for i in range(3)))
    high = Vector(tuple(max(p[i] for p in points) for i in range(3)))
    center = orientation @ ((low + high) / 2)
    cam.location = center + direction * 45
    cam.rotation_euler = orientation.to_euler()
    cam.data.ortho_scale = 1.13 * max(high.x-low.x, 1.6*(high.y-low.y))
    scene.render.filepath = str(out / (name + '.png'))
    bpy.ops.render.render(write_still=True)
