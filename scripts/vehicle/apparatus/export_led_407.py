"""Append Blender indicator atomics and stock GTA lamp textures to the original chunks."""
from copy import deepcopy
import json
from pathlib import Path
import sys

from rig import Rig, dff, merge, native, sphere

source, stock, lens_file, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
rig = Rig(source)
lens = json.loads(lens_file.read_text())
existing = {f.name: (index, f) for index, f in enumerate(rig.d.frame_list)}
original_txd = source.with_suffix(".txd").read_bytes()
stock_bytes = stock.read_bytes()
assert "vehiclelights128" in native(stock_bytes)
for first, prefix, color in ((49, "cad_wlev", (21, 43, 49)),
                              (56, "cad_flev", (52, 30, 22))):
    for row in range(5):
        name = f"{prefix}{row}"
        assert name not in existing
        parent, _ = existing[f"pump_ind_{first+row}"]
        source_atomic = next(a for a in rig.d.atomic_list if a.frame == parent)
        material = deepcopy(rig.d.geometry_list[source_atomic.geometry].materials[0])
        material.textures[0].name = name
        material.color = dff.RGBA(*color, 255)
        geometry = dff.Geometry()
        geometry.has_vertices = geometry.has_normals = 1
        geometry.flags = 0x40
        geometry.materials = [material]
        geometry.vertices, geometry.normals, texcoords = [], [], []
        geometry.triangles = []
        for i, face in enumerate(lens["faces"]):
            offset = len(geometry.vertices)
            for n, v in enumerate(face):
                geometry.vertices.append(dff.Vector(*lens["vertices"][v]))
                geometry.normals.append(dff.Vector(*lens["normals"][v]))
                u, t = lens["uv"][i*3+n]
                texcoords.append(dff.TexCoords(u, 1-t))
            geometry.triangles.append(dff.Triangle(offset+1, offset, 0, offset+2))
        geometry.uv_layers = [texcoords]
        sphere(geometry)
        rig.add(name, parent, (0, 0, 0), geometry)
        # Use the same native texture with distinct names and materials so
        # each instrument lens can be addressed without affecting other lights.
        original_txd = merge(original_txd, stock_bytes, {"vehiclelights128": name})
rig.save(output / "firetruk.dff")
(output / "firetruk.txd").write_bytes(original_txd)
