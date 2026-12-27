"""Build low-poly RenderWare lens geometry in Blender at the ten existing markers."""
import json
import math
from pathlib import Path
import sys

import bpy

output = Path(sys.argv[-1]).resolve()
segments = 12
vertices = [(-.011, 0, 0)]
for depth, radius in ((-.0095, .0067), (-.007, .0078)):
    for i in range(segments):
        angle = 2 * math.pi * i / segments
        vertices.append((depth, radius * math.cos(angle), radius * math.sin(angle)))
faces = []
for i in range(segments):
    a, b = 1 + i, 1 + (i + 1) % segments
    faces.extend(((0, b, a), (a, b, b + segments), (a, b + segments, a + segments)))
mesh = bpy.data.meshes.new("407 tank indicator lens")
mesh.from_pydata(vertices, [], faces)
mesh.update()
uv = mesh.uv_layers.new()
for poly in mesh.polygons:
    poly.use_smooth = True
    for loop in poly.loop_indices:
        point = mesh.vertices[mesh.loops[loop].vertex_index].co
        # Sample the neutral center of the stock lamp atlas patch.
        uv.data[loop].uv = (.1875 + point.y * 2, .375 + point.z * 2)
output.write_text(json.dumps(dict(vertices=vertices, faces=faces,
    normals=[list(v.normal) for v in mesh.vertices],
    uv=[list(uv.data[poly.loop_indices[i]].uv)
        for poly in mesh.polygons for i in range(3)])))
