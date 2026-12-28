"""Render the original Tiller console in an isolated Blender session.

blender --factory-startup --disable-autoexec -b ladder.blend --python-exit-code 1
  --python render_544.py -- OUTPUT TEXTURES [PREVIEWS]
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Quaternion, Vector

out, textures, *preview_paths = map(Path, sys.argv[sys.argv.index("--") + 1:])
out.mkdir(parents=True, exist_ok=True)
scene = bpy.context.scene
source = scene.objects["ladder_control"]
assert len(source.data.vertices) == 967
source_matrix = source.matrix_world.copy()
scene = bpy.data.scenes.new("Tiller interface")
bpy.context.window.scene = scene

# Connected pieces in the original mesh. The center LCD button includes its icon.
pieces = [
    ("stop", 64, 134, "press"), ("dc", 134, 159, "toggle"),
    ("speed", 159, 184, "selector"), ("ladder", 184, 209, "toggle"),
    ("hydraulic", 209, 234, "hold"), ("pattern", 234, 259, "lever"),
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
    filename = "ladderctrl_body.png" if "ladderctrl_body" in atlas.image.name else "ladderctrl_lcd.png"
    atlas.image = bpy.data.images.load(str((textures / filename).resolve()))
    assert tuple(atlas.image.size) == ((1024, 1024) if filename == "ladderctrl_body.png" else (256, 256))
    atlas.interpolation = "Cubic"
    emission = nodes.new("ShaderNodeEmission")
    material.node_tree.links.new(atlas.outputs["Color"], emission.inputs["Color"])
    output = next(n for n in nodes if n.type == "OUTPUT_MATERIAL")
    material.node_tree.links.new(emission.outputs[0], output.inputs["Surface"])
    materials.append(material)

def split(name, faces):
    mesh = source.data.copy()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index not in faces], context="FACES")
    bm.to_mesh(mesh)
    bm.free()
    assert len(mesh.polygons) == len(faces), name
    mesh.transform(source_matrix)
    for i, material in enumerate(materials):
        mesh.materials[i] = material
    obj = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(obj)
    return obj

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

# Lower rings are metal mounting hardware. Keep their original faces in the
# fixed render and share only the seam vertices with the articulated geometry.
fixed_faces = set(range(len(source.data.polygons)))
controls = {}
for name, first, end, kind in pieces:
    island = vertices(first, end)
    fixed_ring = 20 if name == "stop" else 10 if kind in {"lever", "toggle", "selector", "hold"} else 0
    faces = {p.index for p in source.data.polygons
             if set(p.vertices) <= island and max(p.vertices) >= first + fixed_ring}
    if kind != "static":
        assert faces and faces <= fixed_faces, name
        fixed_faces -= faces
    controls[name] = split(name, faces)
    controls[name].hide_render = True
base = split("Console and fixed components", fixed_faces)
assert len(base.data.polygons) + sum(len(controls[name].data.polygons)
    for name, _, _, kind in pieces if kind != "static") == len(source.data.polygons)

camera = bpy.data.objects.new("Console camera", bpy.data.cameras.new("Console camera"))
scene.collection.objects.link(camera)
target = Vector((-0.955, -2.115, 2.19))
camera.location = target + Vector((0, .85, 1.05))
camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.type = "ORTHO"
camera.data.ortho_scale = .735
scene.camera = camera
scene.render.engine = "CYCLES"
scene.cycles.samples = 8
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
base.is_holdout = True
screen = sorted((project(source_matrix @ source.data.vertices[i].co)
                 for i in islands[717]), key=lambda p: p[1])
top, bottom = sorted(screen[:2]), sorted(screen[2:])
profile = {"schema": 3, "width": width, "height": height, "lcd": [*top, *bottom[::-1]], "controls": {}}
preview_poses = {}
# Sample the circular gate on a square grid. Edge samples are projected onto the gate.
grid = 25
steps = (grid - 1) // 2
stick_samples = [(x/steps, y/steps) for y in range(-steps, steps+1) for x in range(-steps, steps+1)]
preview_axes = {
    "extend": ((0, 0), (-.64, .73), (.85, -.28)),
    "turn": ((0, 0), (.71, .53), (-.53, -.76)),
    "lift": ((0, 0), (-.27, -.88), (.46, .65)),
}
for name, _, _, kind in pieces:
    obj = controls[name]
    rest = [v.co.copy() for v in obj.data.vertices]
    hit = bounds([project(v) for v in rest], 5)
    if kind == "static":
        profile["controls"][name] = {"hit": hit, "count": 0}
        continue

    upper = kind in {"toggle", "selector", "hold"} or name == "stop" or name.startswith("page")
    normal = Vector((0, .77, .64)) if upper else Vector((0, 1, 0))
    if kind in {"stick", "lever"}:
        normal = Vector((0, .121, .993))
    coordinates = [v.dot(normal) for v in rest]
    low, high = min(coordinates), max(coordinates)
    foot = [v for v in rest if v.dot(normal) < low + (high-low)*.12]
    pivot = sum(foot, Vector()) / len(foot)
    axis = normal if kind == "dial" else Vector((1, 0, 0))
    count = {"stick": grid*grid, "lever": 17, "hold": 9, "toggle": 9, "selector": 17, "press": 7, "dial": 25}[kind]
    if kind in {"lever", "toggle", "selector", "hold"}:
        joint = [v for v, depth in zip(rest, coordinates) if abs(depth-low-.0027) < .0015]
        assert len(joint) == 5, name
        pivot = sum(joint, Vector()) / len(joint)

    def pose(fraction, xy=None):
        direction = fraction * 2 - 1
        rotation_axis = axis
        if xy is not None:
            x, y = xy
            magnitude = math.hypot(x, y)
            direction = min(1, magnitude)
            # Camera right is -X. Rotate about the in-plane axes to move the
            # full shaft in that direction while the base folds stay seated.
            rotation_axis = (Vector((y, 0, 0)) + x * normal.cross(Vector((-1, 0, 0)))) / magnitude if magnitude else axis
        if kind == "press":
            # Leave the shared mounting seam seated on the face.
            return [v - normal * fraction * (.010 if name == "stop" else .003) *
                    (min(1, (depth-low)/.008) if name == "stop" else 1)
                    for v, depth in zip(rest, coordinates)]
        angle = {"stick": .37, "lever": .48, "hold": .42, "toggle": .42, "selector": .44, "dial": 2.35}[kind]
        result = []
        for v, depth in zip(rest, coordinates):
            if kind == "stick":
                # Keep both rings of the mounting flange seated and move the
                # shaft and grip rigidly from the top of the rubber bellows.
                weight = min(1, max(0, (depth - low - .009) / .035))
            elif kind in {"lever", "toggle", "selector", "hold"}:
                weight = max(0, min(1, (depth - low) / .0027))
            else:
                weight = 1
            result.append(pivot + Quaternion(rotation_axis, angle*direction*weight) @ (v-pivot))
        return result

    if kind == "stick":
        tip = [i for i, depth in enumerate(coordinates) if depth > high - .002]
        grip = lambda positions: project(sum((positions[i] for i in tip), Vector()) / len(tip))
        poses = [pose(.5, xy) for xy in stick_samples]
        preview_poses[name] = [pose(.5, xy) for xy in preview_axes[name]]
        rects = [bounds([project(v) for v in positions], 5) for positions in poses]
        rect = [min(r[0] for r in rects), min(r[1] for r in rects),
                max(r[2] for r in rects), max(r[3] for r in rects)]
        profile["controls"][name] = {"hit": hit, "rect": rect, "count": count,
            "grid": grid, "pivot": project(pivot), "frames": [
                {"rect": r, "grip": grip(positions)} for r, positions in zip(rects, poses)]}
    else:
        poses = [pose(i/(count-1)) for i in range(count)]
        neutral = .5 if kind in {"selector", "dial"} else 0
        preview_poses[name] = [pose(neutral), pose(1), pose(0)]
        rect = bounds([project(v) for pose_vertices in poses for v in pose_vertices], 4)
        rects = [rect] * count
        profile["controls"][name] = {"hit": hit, "rect": rect, "count": count}
    assert 0 <= rect[0] < rect[2] <= width and 0 <= rect[1] < rect[3] <= height, (name, rect)
    obj.hide_render = False
    for i, (pose_vertices, crop) in enumerate(zip(poses, rects)):
        for vertex, position in zip(obj.data.vertices, pose_vertices):
            vertex.co = position
        obj.data.update()
        render(f"{name}-{i}", crop)
    obj.hide_render = True
(out / "tiller-544.json").write_text(json.dumps(profile, indent=2), encoding="utf-8")

if preview_paths:
    base.is_holdout = False
    out = preview_paths[0]
    out.mkdir(parents=True, exist_ok=True)
    for state, filename in enumerate(("neutral", "diagonal", "retained")):
        for name, positions in preview_poses.items():
            obj = controls[name]
            obj.hide_render = False
            for vertex, position in zip(obj.data.vertices, positions[state]):
                vertex.co = position
            obj.data.update()
        render(filename)
