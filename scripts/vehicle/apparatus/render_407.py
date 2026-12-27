"""Render the original 407 pump panels and their independently movable layers."""
import json
import os
import re
import sys
from math import ceil, floor
from pathlib import Path

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

source, output, *generic_txd = map(Path, sys.argv[sys.argv.index("--") + 1:])
output = output.resolve()
output.mkdir(parents=True, exist_ok=True)
extensions = Path(os.environ["APPDATA"]) / "Blender Foundation/Blender/5.2/extensions/user_default"
sys.path.insert(0, os.environ.get("DRAGONFF_PARENT", str(extensions)))
import dragonff
from dragonff.ops.dff_importer import import_dff
from dragonff.ops.txd_importer import import_txd

dragonff.register()
for obj in list(bpy.data.objects):
    bpy.data.objects.remove(obj, do_unlink=True)
textures = {}
for archive in [*generic_txd, source.with_suffix(".txd")]:
    txd = import_txd(dict(file_name=str(archive), skip_mipmaps=True, pack=True))
    textures.update(txd.images)
import_dff(dict(file_name=str(source), txd_images=textures, image_ext="png",
                connect_bones=False, use_mat_split=False, remove_doubles=False,
                create_backfaces=False, group_materials=False, import_normals=True,
                materials_naming="TEX"))
bpy.context.view_layer.update()

# The installed TXD has no pump-shell map for the stock vehiclegeneric256
# slot. Use the dominant neutral steel swatch measured in its 207metal map
# (RGB 107,109,115 in GTA Scout) instead of sampling an engine photograph.
shell_rgb = tuple(((v/255+.055)/1.055)**2.4 for v in (107,109,115))

# Preserve DragonFF's texture and UV bindings and light the imported surfaces.
for mat in bpy.data.materials:
    if not mat.node_tree:
        continue
    for node in list(mat.node_tree.nodes):
        if node.type == "TEX_IMAGE" and node.image:
            texture = mat.name.split(".")[0].lower()
            # The generic atlas can map its engine photo over the pump shell.
            # Keep the DFF base material for these shared vehicle placeholders.
            if not node.image.packed_file or texture in {
                "vehiclegeneric256", "vehicle_generic_smallspecmap", "vehiclelights128",
            }:
                mat.node_tree.nodes.remove(node)
                continue
        if node.type == "BSDF_PRINCIPLED":
            if mat.name.split(".")[0].lower() == "vehiclegeneric256":
                base = node.inputs["Base Color"]
                for link in list(base.links):
                    mat.node_tree.links.remove(link)
                base.default_value = (*shell_rgb,1)
                node.inputs["Metallic"].default_value = .43
                node.inputs["Roughness"].default_value = .42
                continue
            chrome = "chrome" in mat.name or "metal" in mat.name
            node.inputs["Metallic"].default_value = .62 if chrome else .06
            node.inputs["Roughness"].default_value = .33 if chrome else .47
            # A small texture-driven fill keeps printed inks legible without
            # rolling saturated pigments through the AgX highlight shoulder.
            base = node.inputs["Base Color"]
            if base.is_linked and not chrome:
                mat.node_tree.links.new(base.links[0].from_socket, node.inputs["Emission Color"])
                node.inputs["Emission Strength"].default_value = .18

scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 6
scene.cycles.use_denoising = True
scene.cycles.use_adaptive_sampling = False
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.50, .50, .50, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = .31
scene.cycles.max_bounces = 2
scene.cycles.transparent_max_bounces = 12
scene.view_settings.view_transform = "Standard"
scene.view_settings.exposure = -.55
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.resolution_percentage = 100
scene.render.use_crop_to_border = True
mesh = {o.name: o for o in scene.objects if o.type == "MESH"}
def studio(side, sign, mid):
    for name, offset, energy, size in (
        ("Key", (1.8, -.75, 1.25), 118, 1.65),
        ("Fill", (1.3, 1.15, .35), 46, 1.35),
        ("Bounce", (1.0, -.2, -.85), 24, 1.45),
    ):
        data = bpy.data.lights.new(side + " " + name, "AREA")
        data.energy, data.shape, data.size = energy, "DISK", size
        light = bpy.data.objects.new(data.name, data)
        scene.collection.objects.link(light)
        light.location = mid + Vector((sign * offset[0], *offset[1:]))
        light.rotation_euler = (mid - light.location).to_track_quat("-Z", "Y").to_euler()
        yield light

previous_lights = []


frames = Path(__file__).resolve().parents[3] / "client/apparatus/frames.inc"
controls = {name: (kind, key) for name, kind, key in
            re.findall(r'\{0,"([^"]+)","([^"]+)","([^"]*)"', frames.read_text())}
profile = {}
mapping = json.loads(Path(__file__).with_name("controls_407.json").read_text())

def extract(panel, name, faces):
    def edit(data, keep):
        bm = bmesh.new()
        bm.from_mesh(data)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if (f.index in faces) != keep],
                         context="FACES")
        bm.to_mesh(data)
        bm.free()
    part = panel.copy()
    part.data = panel.data.copy()
    part.name = name
    scene.collection.objects.link(part)
    edit(part.data, True)
    edit(panel.data, False)
    mesh[name] = part
    return part


def render(name, objects, bounds=None):
    selected = set(objects)
    for obj in mesh.values():
        obj.hide_render = obj not in selected
    scene.render.use_border = bounds is not None
    if bounds:
        x, y, right, bottom = bounds
        scene.render.border_min_x = (x + .001) / width
        scene.render.border_max_x = min(1, (right + .001) / width)
        scene.render.border_min_y = (height - bottom + .001) / height
        scene.render.border_max_y = min(1, (height - y + .001) / height)
    scene.render.filepath = str(output / (name + ".png"))
    bpy.ops.render.render(write_still=True)

for sign, side in [(-1, "left"), (1, "right")]:
    panel = mesh["pump_" + side]
    box = [panel.matrix_world @ Vector(corner) for corner in panel.bound_box]
    ymin, ymax = min(p.y for p in box), max(p.y for p in box)
    zmin, zmax = min(p.z for p in box), max(p.z for p in box)
    mid = Vector((0, (ymin + ymax) / 2, (zmin + zmax) / 2))
    zone_y, zone_half_length = mid.y, (ymax-ymin)/2
    if side == "right":
        ymin = min(ymin, -.72)
        mid.y = (ymin + ymax) / 2
    width, height = 1600, ceil(1600 * (zmax - zmin + .07) / (ymax - ymin + .07))
    bpy.ops.object.camera_add()
    cam = scene.camera = bpy.context.object
    cam.name = "Pump " + side
    cam.data.type = "ORTHO"
    cam.data.clip_end = 2.98
    for light in previous_lights:
        light.hide_render = True
    previous_lights = list(studio(side, sign, mid))
    scene.render.resolution_x, scene.render.resolution_y = width * 2, height * 2
    cam.data.ortho_scale = ymax - ymin + .07
    cam.location = mid + Vector((sign * 3, 0, 0))
    cam.rotation_euler = Vector((-sign, 0, 0)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.view_layer.update()

    def pixel(point):
        p = world_to_camera_view(scene, cam, point)
        return [p.x * width, (1 - p.y) * height]

    parts = [o for name, o in mesh.items() if name in controls and
             controls[name][0] != "static" and sign * o.matrix_world.translation.x > 0]
    authored = {layer["name"]: layer for layer in mapping[side]["layers"]}
    # The original DFF contains these castings in the panel mesh. Separate
    # front-facing geometry in the existing control regions, preserving UVs.
    for name, layer in authored.items():
        if layer["kind"] not in ("cap", "lever"):
            continue
        x0, y0, x1, y1 = layer["bounds"]
        positions = [panel.matrix_world @ v.co for v in panel.data.vertices]
        depth = (0.918 if side == "left" else 0.889) if layer["kind"] == "cap" else .87
        candidates = {v for v, pos in enumerate(positions)
                      if sign * pos.x > depth and
                      x0 <= (p := pixel(pos))[0] <= x1 and y0 <= p[1] <= y1}
        faces = {f.index for f in panel.data.polygons if all(v in candidates for v in f.vertices)}
        if faces:
            parts.append(extract(panel, name, faces))
        else:
            print("No separate casting geometry:", name, flush=True)
    # Four original handles are printed on faces with no separate rod.
    # Reuse the metal of the matching original Crosslay part behind each face.
    attachments = {}
    for obj in parts:
        if obj.name not in {"pump_pull_93", "pump_pull_101", "pump_pull_104", "pump_pull_111"}:
            continue
        donor = mesh["pump_pull_30"]
        rod = donor.copy()
        rod.data = donor.data.copy()
        rod.name = obj.name + "_hardware"
        scene.collection.objects.link(rod)
        bm = bmesh.new()
        bm.from_mesh(rod.data)
        metal = {i for i, mat in enumerate(rod.data.materials) if "chrome" in mat.name}
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in metal],
                         context="FACES")
        bm.to_mesh(rod.data)
        bm.free()
        rod.parent = obj
        rod.matrix_parent_inverse = Matrix.Identity(4)
        rod.matrix_basis = Matrix.Translation(Vector((.016, 0, 0)))
        mesh[rod.name] = rod
        attachments[obj.name] = rod
    bpy.context.view_layer.update()
    static = [mesh["pump_panel"], mesh["chassis"], panel] + [
        o for o in mesh.values() if o.name.startswith("dial_mask_") or
        o.name in ("pump_ind_25", "pump_ind_26")]
    scene.frame_set(1)
    render(side, static)
    layers = []
    for obj in parts:
        name = obj.name
        layer = authored.get(name)
        if not layer:
            continue
        kind, key = layer["kind"], layer["key"]
        lens = None
        if kind == "indicator":
            number = int(name.rsplit("_", 1)[1])
            lens_name = ("cad_flev" + str(number-56) if number >= 56
                         else "cad_wlev" + str(number-49))
            lens = mesh[lens_name]
        capture = [obj]
        if lens:
            capture.append(lens)
        if name in attachments:
            capture.append(attachments[name])
        bounds, pivot = layer["bounds"], layer["pivot"]
        original = obj.matrix_world.copy()
        points = [part.matrix_world @ v.co for part in capture for v in part.data.vertices]
        center = original.translation if kind not in ("cap", "lever") else sum(
            points, Vector()) / len(points)
        steps = 1 if kind == "gauge" else 2 if kind in ("button", "indicator") else 9
        matrices = []
        coords = []
        hit_rects = []
        for index in range(steps):
            v = index / max(1, steps - 1)
            rotation = Matrix.Rotation(sign * v * (4.2 if kind == "rotary" else
                .55 if kind == "lever" else 0), 4, "X")
            if kind == "cap":
                rotation = Matrix.Rotation(sign * 1.06*v, 4, "Y")
            stroke = {"pull": .048, "button": -.009, "cap": .10}.get(kind, 0)
            motion = Vector((sign * v * stroke, 0,
                            (-.15 if kind == "cap" else .017 if kind == "pull" else 0)*v))
            transform = Matrix.Translation(center + motion) @ rotation @ Matrix.Translation(-center)
            matrices.append(transform @ original)
            pose = [pixel(transform @ point) for point in points]
            coords.extend(pose)
            hit_rects.append([min(p[i] for p in pose) for i in (0, 1)] +
                             [max(p[i] for p in pose) for i in (0, 1)])
        crop = [max(0, floor(min(p[axis] for p in coords))-3) for axis in (0, 1)]
        crop += [min(limit, ceil(max(p[axis] for p in coords))+3)
                 for axis, limit in enumerate((width, height))]
        filenames = []
        emitter = None
        if lens:
            material = lens.data.materials[0]
            emitter = next(n for n in material.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
            base = emitter.inputs["Base Color"]
            for color in (base, emitter.inputs["Emission Color"]):
                for link in list(color.links):
                    material.node_tree.links.remove(link)
            number = int(name.rsplit("_", 1)[1])
            foam = number >= 56
            refill = number in (53, 60)
            base.default_value = ((.12, .018, .009, 1) if refill else
                                  (.11, .043, .012, 1) if foam else (.012, .065, .09, 1))
            emitter.inputs["Emission Color"].default_value = ((1, .08, .026, 1) if refill else
                (.10, .65, .17, 1) if number in (49, 56) else (1, .34, .085, 1))
        # Key the poses in parent space before evaluating the render frames.
        parent = (obj.parent.matrix_world @ obj.matrix_parent_inverse
                  if obj.parent else Matrix.Identity(4))
        rotation_path = {"QUATERNION": "rotation_quaternion", "AXIS_ANGLE": "rotation_axis_angle"}.get(
            obj.rotation_mode, "rotation_euler")
        for index, matrix in enumerate(matrices):
            if emitter:
                strength = emitter.inputs["Emission Strength"]
                strength.default_value = .58 * index
                strength.keyframe_insert(data_path="default_value", frame=1 + index)
            obj.matrix_basis = parent.inverted() @ matrix
            obj.keyframe_insert(data_path="location", frame=1 + index)
            obj.keyframe_insert(data_path=rotation_path, frame=1 + index)
        for index, matrix in enumerate(matrices):
            scene.frame_set(1 + index)
            error = max(abs(obj.matrix_world[row][column] - matrix[row][column])
                        for row in range(4) for column in range(4))
            if error > .0005:
                raise ValueError(f"Pose evaluation failed for {name} at frame {1 + index}: {error}")
            filename = name + "_" + str(index)
            render(filename, capture, crop)
            filenames.append(filename + ".png")
        scene.frame_set(1)
        layers.append(dict(name=name, kind=kind, key=key, bounds=bounds, pivot=pivot,
                           crop=crop, frames=filenames, hitRects=hit_rects))
    # The fascia contains legends and flush membrane controls in a single
    # surface. Its native graphics remain in the base render.
    for name, layer in authored.items():
        if not any(entry["name"] == name for entry in layers):
            layers.append({k: layer[k] for k in ("name", "kind", "key", "bounds", "pivot")})
    if side == "left":
        scene.frame_set(2)
        led_objects = [o for o in parts if o.name.startswith("pump_ind_")]
        lenses = [o for o in mesh.values() if o.name.startswith(("cad_wlev", "cad_flev"))]
        render("physical-leds", static + led_objects + lenses, [1015, 298, 1340, 506])
        scene.frame_set(1)
    profile[side] = dict(size=[width, height], zone=[round(max(sign*p.x for p in box), 4)*sign,
        round(zone_y, 4), round(mid.z, 4), round(zone_half_length, 4)], layers=layers, displays=mapping[side]["displays"])
for obj in mesh.values():
    obj.hide_render = False
scene.frame_end = 9
scene.frame_set(1)
scene.render.use_border = False
bpy.ops.wm.save_as_mainfile(filepath=str(output / "firetruck-407.blend"))
(output / "profile.json").write_text(json.dumps(profile, indent=2) + "\n")
