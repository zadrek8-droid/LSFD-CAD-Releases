import bpy,json
from mathutils import Vector
bpy.ops.wm.open_mainfile(filepath=str(__import__('pathlib').Path('orig4.blend').resolve()))
o=bpy.data.collections['pump'].objects[0]
m=o.data
print('INFO',o.matrix_world,[(i,s.name) for i,s in enumerate(o.material_slots)])
json.dump([[list(o.matrix_world@v.co) for v in m.vertices],[[*p.vertices,p.material_index] for p in m.polygons],[list(u.uv) for u in m.uv_layers.active.data]],open('mesh.json','w'))
json.dump([list(n.vector) for n in m.corner_normals],open("norm.json","w"))
