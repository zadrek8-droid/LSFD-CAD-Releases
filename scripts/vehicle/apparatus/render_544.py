"""Render the original Tiller console in an isolated Blender session.

blender --factory-startup --disable-autoexec -b ladder.blend --python-exit-code 1
  --python render_544.py -- OUTPUT
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Quaternion, Vector

out = Path(sys.argv[sys.argv.index("--") + 1])
out.mkdir(parents=True, exist_ok=True)
scene = bpy.context.scene
source = scene.objects["ladder_control"]
assert len(source.data.vertices) == 967

# Connected pieces in the original mesh. The center LCD button includes its icon.
pieces = [
    ("stop", 64, 134, "press"), ("dc", 134, 159, "toggle"),
    ("speed", 159, 184, "selector"), ("ladder", 184, 209, "toggle"),
    ("hydraulic", 209, 234, "toggle"), ("pattern", 234, 259, "lever"),
    ("monitorTurn", 259, 284, "lever"), ("monitorLift", 284, 309, "lever"),
    ("extend", 309, 413, "stick"), ("turn", 413, 517, "stick"),
    ("lift", 517, 621, "stick"), ("page1", 661, 669, "press"),
    ("page2", 669, 677, "press"), ("page3", 677, 701, "press"),
    ("page4", 701, 709, "press"), ("page5", 709, 717, "press"),
    ("volume", 736, 754, "dial"), ("talk", 754, 766, "press"),
    ("speaker", 774, 842, "static"),
]
# The Engine ink pass uses the original atlas in emission with Standard view.
# Apply that treatment to the entire opaque console to retain its printed ink.
materials = []
for original in source.data.materials:
    material = original.copy()
    nodes = material.node_tree.nodes
    atlas = next(n for n in nodes if n.type == "TEX_IMAGE")
    assert atlas.image.packed_file
    atlas.interpolation = "Cubic"
    emission = nodes.new("ShaderNodeEmission")
    material.node_tree.links.new(atlas.outputs["Color"], emission.inputs["Color"])
    output = next(n for n in nodes if n.type == "OUTPUT_MATERIAL")
    material.node_tree.links.new(emission.outputs[0], output.inputs["Surface"])
    materials.append(material)

def split(name, indices):
    mesh = source.data.copy()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.index not in indices], context="VERTS")
    bm.to_mesh(mesh)
    bm.free()
    mesh.transform(source.matrix_world)
    for i, material in enumerate(materials):
        mesh.materials[i] = material
    obj = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(obj)
    return obj

for obj in scene.objects:
    obj.hide_render = True
# Some islands have interleaved vertices. Select by connectivity, using only
# the first vertex index as the donor identifier.
neighbors = [set() for _ in source.data.vertices]
for edge in source.data.edges:
    a, b = edge.vertices
    neighbors[a].add(b)
    neighbors[b].add(a)
unvisited = set(range(len(neighbors)))
islands = {}
while unvisited:
    first = min(unvisited)
    queue = [first]
    unvisited.remove(first)
    for i in queue:
        adjacent = neighbors[i] & unvisited
        queue.extend(sorted(adjacent))
        unvisited -= adjacent
    islands[first] = set(queue)

def vertices(first, end):
    return set.union(*(group for index, group in islands.items() if first <= index < end))

animated = set.union(*(vertices(first, end) for _, first, end, kind in pieces if kind != "static"))
base = split("Console and fixed components", set(range(967)) - animated)
controls = {name: split(name, vertices(first, end)) for name, first, end, _ in pieces}

camera = bpy.data.objects.new("Console camera", bpy.data.cameras.new("Console camera"))
scene.collection.objects.link(camera)
target = Vector((-0.955, -2.115, 2.19))
camera.location = target + Vector((0, .85, 1.05))
camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.type = "ORTHO"
camera.data.ortho_scale = .735
scene.camera = camera
scene.render.engine = "CYCLES"
scene.cycles.samples = 12
scene.cycles.use_denoising = False
scene.render.resolution_percentage = 100
width, height = 1824, 1984
scene.render.resolution_x, scene.render.resolution_y = width, height
scene.render.film_transparent = True
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "None"
scene.view_settings.exposure = 0
scene.view_settings.gamma = 1
bpy.context.view_layer.update()

def project(p):
    q = world_to_camera_view(scene, camera, p)
    return [q.x * width, (1 - q.y) * height]

def render(name, rect=None):
    scene.render.use_border = rect is not None
    scene.render.use_crop_to_border = rect is not None
    if rect:
        l, t, r, b = rect
        scene.render.border_min_x, scene.render.border_max_x = (l + .01) / width, (r + .01) / width
        scene.render.border_min_y, scene.render.border_max_y = (height - b + .01) / height, (height - t + .01) / height
    scene.render.filepath = str((out / (name + ".png")).resolve())
    bpy.ops.render.render(write_still=True)

def bounds(points, padding=0):
    xs, ys = zip(*points)
    return [math.floor(min(xs))-padding, math.floor(min(ys))-padding,
            math.ceil(max(xs))+padding, math.ceil(max(ys))+padding]

base.hide_render = False
render("base")
base.hide_render = True
screen = sorted((project(source.matrix_world @ source.data.vertices[i].co)
                 for i in islands[717]), key=lambda p: p[1])
top, bottom = sorted(screen[:2]), sorted(screen[2:])
profile = {"width": width, "height": height, "lcd": [*top, *bottom[::-1]], "controls": {}}
for name, _, _, kind in pieces:
    obj = controls[name]
    rest = [v.co.copy() for v in obj.data.vertices]
    hit = bounds([project(v) for v in rest], 5)
    if kind == "static":
        profile["controls"][name] = {"hit": hit, "count": 0}
        continue

    normal = Vector((0, .77, .64)) if name in {"stop", "dc", "speed", "ladder", "hydraulic"} or name.startswith("page") else Vector((0, 1, 0))
    if kind in {"stick", "lever"}:
        normal = Vector((0, .116, .993))
    coordinates = [v.dot(normal) for v in rest]
    low, high = min(coordinates), max(coordinates)
    foot = [v for v in rest if v.dot(normal) < low + (high-low)*.12]
    pivot = sum(foot, Vector()) / len(foot)
    axis = Vector((1, 0, 0)) if name not in {"turn", "monitorTurn"} else Vector((0, -.993, .116))
    if kind == "dial":
        axis = normal
    count = {"stick": 25, "lever": 17, "toggle": 9, "selector": 17, "press": 7, "dial": 25}[kind]

    def pose(fraction):
        direction = fraction * 2 - 1
        if kind == "press":
            return [v - normal * fraction * (.013 if name == "stop" else .005) for v in rest]
        angle = {"stick": .34, "lever": .36, "toggle": .40, "selector": .44, "dial": 2.35}[kind]
        if kind == "toggle":
            direction = fraction
        result = []
        for v, depth in zip(rest, coordinates):
            # Keep the boot's mounting ring seated and bend the original folds.
            weight = min(1, max(0, (depth - low) / ((high-low)*.40))) if kind == "stick" else 1
            result.append(pivot + Quaternion(axis, angle*direction*weight) @ (v-pivot))
        return result

    poses = [pose(i/(count-1)) for i in range(count)]
    rect = bounds([project(v) for pose_vertices in poses for v in pose_vertices], 4)
    assert 0 <= rect[0] < rect[2] <= width and 0 <= rect[1] < rect[3] <= height, (name, rect)
    obj.hide_render = False
    for i, pose_vertices in enumerate(poses):
        for vertex, position in zip(obj.data.vertices, pose_vertices):
            vertex.co = position
        obj.data.update()
        render(f"{name}-{i}", rect)
    obj.hide_render = True
    profile["controls"][name] = {"hit": hit, "rect": rect, "count": count}
(out / "tiller-544.json").write_text(json.dumps(profile, indent=2), encoding="utf-8")
