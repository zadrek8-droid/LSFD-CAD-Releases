import os
exec(open(os.path.join(os.environ['LSFD_VEHICLE_WORK'],'audit.py')).read().split('result={}')[0])
from mathutils import Vector
before=json.loads((work/'blender-audit.json').read_text())['firetruk.dff']
for o in list(bpy.data.objects): bpy.data.objects.remove(o,do_unlink=True)
import_dff(dict(file_name=str(work/'staged/firetruk.dff'),txd_images={},image_ext='png',connect_bones=False,
    use_mat_split=False,remove_doubles=False,create_backfaces=False,group_materials=False,
    import_normals=True,materials_naming='TEX'))
bpy.context.view_layer.update()
after=scan()
assert {(o['name'],o['parent'],o['faces']) for o in before if o['name']!='interiormain'} == {(o['name'],o['parent'],o['faces']) for o in after if o['name']!='interiormain'}
inside=bpy.data.objects['interiormain']
ref=json.loads((work/'screen.json').read_text())
count=0
for p in inside.data.polygons:
 if not inside.data.materials[p.material_index].name.startswith('lsfd_mdt_screen'): continue
 count+=1
 for i in p.loop_indices:
  v=inside.matrix_world @ inside.data.vertices[inside.data.loops[i].vertex_index].co
  uv=inside.data.uv_layers.active.data[i].uv
  assert any((Vector(row['point'])-v).length < .0001 and (Vector(row['uv'])-uv).length < .0001 for row in ref), (v,uv)
assert count==2,count
print('Reimport verified',len(after),'objects, matching screen coordinates and UV')
