"""Export Engine 11 cab fixtures with Blender and DragonFF."""
import math
import os
from pathlib import Path
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.environ["DRAGONFF_PARENT"])
import dragonff
from dragonff.gtaLib import dff
from dragonff.ops.dff_exporter import export_dff
from dragonff.ops.dff_importer import import_dff

dragonff.register()
source, output = map(Path, sys.argv[sys.argv.index("--") + 1:])
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete()
import_dff(dict(file_name=str(source), txd_images={}, image_ext="png",
                connect_bones=False, use_mat_split=False, remove_doubles=False,
                create_backfaces=False, group_materials=False, import_normals=True,
                materials_naming="TEX"))
bpy.context.view_layer.update()
assert "lsfd_mdt_screen" in bpy.data.materials

def make_material(name, rgb, texture=None):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    shader = material.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = [
        min(1, (channel + .25) / 255) for channel in rgb
    ] + [1]
    shader.inputs["Roughness"].default_value = .54
    material.diffuse_color = shader.inputs["Base Color"].default_value
    material.dff.ambient = .8
    material.dff.diffuse = 1
    if texture:
        node = material.node_tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(output / (texture + ".png")))
        material.node_tree.links.new(node.outputs["Color"], shader.inputs["Base Color"])
    return material

housing = make_material("Cab lamp graphite housing", (57, 57, 55))
bezel = make_material("Cab lamp satin bezel", (113, 109, 102))
white = make_material("Cab lamp white diffuser", (0, 16, 255), "cab_led_white")
red = make_material("Cab lamp red diffuser", (255, 8, 128), "cab_led_red")
mounts = [
    ("light_night",  -.49, 3.10, .22, .105, white),
    ("light_night3",  .62, 3.22, .22, .105, white),
    ("light_night4", -.65, 1.81, .26, .125, white),
    ("light_night5",  .65, 1.81, .26, .125, white),
    ("light_night2",  .43, 3.37, .15, .074, red),
]
vertices, faces, slots = [], [], []
lights = []
roof = bpy.data.objects["intr"]
depsgraph = bpy.context.evaluated_depsgraph_get()
for name, x, y, width, length, lens in mounts:
    def roof_z(px, py):
        hit, point, *_ = roof.ray_cast(
            roof.matrix_world.inverted() @ Vector((px, py, 1.46)), Vector((0, 0, 1)))
        assert hit, (px, py)
        return (roof.matrix_world @ point).z

    z = roof_z(x, y)
    assert 1.50 < z < 1.55
    for dx in (-width / 2, width / 2):
        for dy in (-length / 2, length / 2):
            assert abs(roof_z(x + dx, y + dy) - z) < .004

    start = len(vertices)
    for index, (inset, depth) in enumerate([
        (.008, -.002), (0, .006), (0, .019), (.006, .025),
        (.018, .025), (.022, .029), (.025, .029)
    ]):
        a, b = width / 2 - inset, length / 2 - inset
        corner = min(.014, b * .55)
        outline = [(-a+corner,-b), (a-corner,-b), (a,-b+corner), (a,b-corner),
                   (a-corner,b), (-a+corner,b), (-a,b-corner), (-a,-b+corner)]
        vertices.extend((x + u, y + v, z - depth) for u, v in outline)
        if index:
            ring = start + index * 8
            for j in range(8):
                k = (j + 1) % 8
                faces.append((ring-8+j, ring+j, ring+k, ring-8+k))
                slots.append(0 if index < 3 else 1)
    faces.append(tuple(reversed(range(start + 48, start + 56))))
    slots.append(2 if lens == white else 3)
    lights.append((name, Vector((x, y, z - .032)), lens))

mesh = bpy.data.meshes.new("Cab LED fixtures")
mesh.from_pydata(vertices, [], faces)
mesh.update()
fixture = bpy.data.objects.new("cab_led_fixtures", mesh)
bpy.context.collection.objects.link(fixture)
fixture.dff.type = "OBJ"
fixture.dff.export_normals = True
for material in (housing, bezel, white, red):
    mesh.materials.append(material)
uv = mesh.uv_layers.new(name="UVMap")
for polygon, slot in zip(mesh.polygons, slots):
    polygon.material_index = slot
    points = [mesh.vertices[mesh.loops[i].vertex_index].co for i in polygon.loop_indices]
    xmin, xmax = min(p.x for p in points), max(p.x for p in points)
    ymin, ymax = min(p.y for p in points), max(p.y for p in points)
    zmin, zmax = min(p.z for p in points), max(p.z for p in points)
    for i, p in zip(polygon.loop_indices, points):
        u = (p.x - xmin) / (xmax - xmin) if xmax - xmin > 1e-6 else (p.y - ymin) / max(ymax-ymin, 1e-6)
        v = (p.y - ymin) / max(ymax-ymin, 1e-6) if zmax-zmin < 1e-6 else (p.z-zmin)/(zmax-zmin)
        uv.data[i].uv = (.035 + .93 * u, .06 + .88 * (1-v))

bpy.ops.object.select_all(action="DESELECT")
fixture.select_set(True)
for name, position, lens in lights:
    dummy = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(dummy)
    dummy.location = position
    dummy.rotation_euler.x = -math.pi / 2
    dummy.dff.type = "OBJ"
    dummy.select_set(True)
bpy.context.view_layer.objects.active = fixture
model = dff.dff()
model.load_file(str(source))
bpy.context.view_layer.update()
export_dff(dict(selected=True, export_frame_names=True, exclude_geo_faces=False,
                mass_export=False, preserve_positions=True, preserve_rotations=True,
                directory=str(output), version=model.rw_version, export_coll=False,
                coll_ext_type="COLL", apply_coll_trans=False, from_outliner=False,
                file_name=str(output / "fixtures.dff")))

# Use the extracted dictionary textures to preview the existing interior.
for material in bpy.data.materials:
    if not material.use_nodes:
        continue
    for node in list(material.node_tree.nodes):
        if node.type != "TEX_IMAGE":
            continue
        if node.image is None:
            material.node_tree.nodes.remove(node)
            continue
        basename = Path(node.image.filepath or node.image.name).stem.lower()
        file = output / (basename + ".png")
        if file.is_file():
            node.image = bpy.data.images.load(str(file), check_existing=True)
        else:
            material.node_tree.nodes.remove(node)
            if basename == "vehiclegeneric256":
                shader = material.node_tree.nodes.get("Principled BSDF")
                shader.inputs["Base Color"].default_value = (.17, .17, .16, 1)

scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 20
scene.cycles.use_denoising = True
scene.render.resolution_x = 960
scene.render.resolution_y = 640
scene.render.resolution_percentage = 100
scene.world = bpy.data.worlds.new("Cab preview")
scene.world.use_nodes = True
world_background = scene.world.node_tree.nodes.get("Background")
camera = bpy.data.objects.new("Cab preview", bpy.data.cameras.new("Cab preview"))
scene.collection.objects.link(camera)
scene.camera = camera
camera.data.clip_start = .035
camera.data.lens = 22

def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()

def lamp(name, position, target, watts, color, size):
    light = bpy.data.lights.new(name, "AREA")
    light.energy, light.color, light.size = watts, color, size
    obj = bpy.data.objects.new(name, light)
    scene.collection.objects.link(obj)
    obj.location = position
    aim(obj, target)
    return obj

fill = lamp("Preview soft fill", (0, 2.48, 1.10), (0, 3.18, 1.43),
            45, (.84, .90, 1), .55)
rear_fill = lamp("Preview crew fill", (0, 2.65, 1.23), (0, 1.66, .97),
                 40, (.90, .94, 1), .46)
preview = [lamp(name + " simulation", p, p + Vector((0, 0, -1)),
                0, (1, .94, .82) if lens == white else (1, .05, .025), .13)
           for name, p, lens in lights]
for night in (False, True):
    world_background.inputs["Strength"].default_value = .11 if night else .70
    fill.data.energy = 5 if night else 45
    rear_fill.data.energy = 2 if night else 40
    for obj, (_, _, lens) in zip(preview, lights):
        obj.data.energy = (8 if lens == white else 3) if night else 0
    for material, name in ((white, "cab_led_white"), (red, "cab_led_red")):
        shader = material.node_tree.nodes.get("Principled BSDF")
        node = next(n for n in material.node_tree.nodes if n.type == "TEX_IMAGE")
        node.image = bpy.data.images.load(str(output / (name + ("_on" if night else "") + ".png")), check_existing=True)
        material.node_tree.links.new(node.outputs["Color"], shader.inputs["Emission Color"])
        shader.inputs["Emission Strength"].default_value = 2 if night else 0
    for label, location, target in (
        ("front", (0, 2.50, 1.12), (0, 3.36, 1.22)),
        ("crew", (0, 2.79, 1.08), (0, 1.73, 1.20)),
        ("mdt", (.675, 2.972, .986), (.4342, 3.3162, .8865)),
    ):
        camera.location = location
        aim(camera, target)
        camera.data.lens = 36 if label == "mdt" else 18
        scene.render.filepath = str(output / (label + ("-night.png" if night else "-day.png")))
        bpy.ops.render.render(write_still=True)
