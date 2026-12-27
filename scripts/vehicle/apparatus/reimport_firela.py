"""Reimport the unified DFF and TXD with DragonFF and save the editable scene."""
import json
import os
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.environ["DRAGONFF_PARENT"])
import dragonff
from dragonff.gtaLib import col
from dragonff.ops.dff_importer import import_dff
from dragonff.ops.txd_importer import import_txd

dragonff.register()
source, profile, output = map(Path, sys.argv[sys.argv.index("--") + 1:])
for obj in list(bpy.data.objects):
    bpy.data.objects.remove(obj, do_unlink=True)
for collection in list(bpy.context.scene.collection.children):
    bpy.data.collections.remove(collection)

textures = import_txd(dict(file_name=str(source.with_suffix(".txd")),
                           skip_mipmaps=True, pack=True))
imported = import_dff(dict(file_name=str(source), txd_images=textures.images,
                           image_ext="png", connect_bones=False, use_mat_split=False,
                           remove_doubles=False, create_backfaces=False,
                           group_materials=False, import_normals=True, materials_naming="TEX"))
bpy.context.view_layer.update()

assert len(imported.dff.clumps) == 1
clump = imported.dff.clumps[0]
frames = clump.frame_list
assert len({f.name for f in frames}) == len(frames)
assert [f.name for f in frames if f.parent == -1] == ["firela"]
assert all(-1 <= f.parent < i for i, f in enumerate(frames))
by_name = {f.name: i for i, f in enumerate(frames)}
for parent, children in {
    "firela": ["chassis_dummy", "wheel_lf_dummy", "wheel_rf_dummy", "headlights"],
    "chassis_dummy": ["cad_hitch", "chassis", "door_rf_dummy", "door_lf_dummy"],
    "cad_hitch": ["cad_rearbase"],
    "cad_rearbase": ["rear_chassis", "wheel_lb_dummy", "wheel_rb_dummy",
                     "cad_turn", "cad_armL", "cad_armR"],
    "cad_turn": ["cad_console", "cad_boom", "cad_cylL", "cad_cylR"],
    "cad_console": ["cad_stick0", "cad_stick1", "cad_stick2", "cad_switch5"],
    "cad_boom": ["cad_mid", "cad_lamps"],
    "cad_mid": ["cad_tip"],
    "cad_cylL": ["cad_ramL"],
    "cad_cylR": ["cad_ramR"],
    "cad_armL": ["cad_footL"],
    "cad_armR": ["cad_footR"],
    "door_lf_dummy": ["door_lf_ok", "window_lf"],
}.items():
    assert all(frames[by_name[child]].parent == by_name[parent] for child in children), parent

rear = imported.objects[by_name["cad_rearbase"]]
hinge = imported.objects[by_name["cad_hitch"]]
female = imported.objects[by_name["attach_female"]]
male = imported.objects[by_name["r_attach_male"]]
assert (female.matrix_world.translation - male.matrix_world.translation).length < .0001
rows = json.loads(profile.read_text())
for row in rows:
    index = by_name[row["frame"]]
    obj = imported.objects[index]
    assert obj.type == 'MESH' and len(obj.data.polygons) > 0, row["frame"]
    p = rear.matrix_world.inverted() @ obj.matrix_world.translation
    assert (p - Vector(row["pivot"])).length < .0001, row["frame"]
    row["parent"] = frames[index].parent
    row["space"] = "cad_rearbase"

console = imported.objects[by_name["cad_console"]]
cab = imported.objects[by_name["chassis"]]
old_console = console.matrix_world.translation.copy()
old_cab = cab.matrix_world.translation.copy()
rest = hinge.matrix_basis.copy()
hinge.matrix_basis = rest @ Matrix.Rotation(.4, 4, "Z")
bpy.context.view_layer.update()
assert (console.matrix_world.translation - old_console).length > .2
assert (cab.matrix_world.translation - old_cab).length < .0001
assert (female.matrix_world.translation - male.matrix_world.translation).length < .0001
hinge.matrix_basis = rest
bpy.context.view_layer.update()

decoded_col = col.coll()
assert len(clump.collisions) == 1
decoded_col.load_memory(clump.collisions[0].data)
model, = decoded_col.models
assert model.version == 3 and model.model_name == "firela" and len(model.boxes) == 9
assert all(all(a < b for a, b in zip(box.min, box.max)) for box in model.boxes)
assert len(bpy.context.scene.collection.children) == 1
referenced = set()
for geometry in clump.geometry_list:
    for material in geometry.materials:
        slots = list(material.textures)
        slots.extend(effect.env_map for effect in material.plugins.get("env_map", []))
        slots.extend(effect.texture for effect in material.plugins.get("dual", []))
        for effect in material.plugins.get("bump_map", []):
            slots.extend((effect.bump_map, effect.height_map))
        for texture in filter(None, slots):
            referenced.add(texture.name.lower())
            if texture.mask:
                referenced.add(texture.mask.lower())
        for specular in material.plugins.get("spec", []):
            name = specular.texture.split(b"\0")[0].decode("latin1").lower()
            if name:
                referenced.add(name)
assert referenced == set(textures.images), (referenced - set(textures.images),
                                            set(textures.images) - referenced)
assert all(images[0].size[0] > 0 and images[0].packed_file for images in textures.images.values())
bpy.ops.wm.save_as_mainfile(filepath=str(output.resolve()))
output.with_name("truck.json").write_text(json.dumps(rows, indent=2) + "\n", encoding="ascii")
print(f"DragonFF: 1 clump, {len(frames)} frames, {len(clump.atomic_list)} atomics, "
      f"{len(textures.images)} textures and {len(model.boxes)} collision boxes")
