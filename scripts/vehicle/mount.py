import os
exec(open(os.path.join(os.environ['LSFD_VEHICLE_WORK'],'audit.py')).read().split('result={}')[0])
import bmesh, math
from mathutils import Matrix, Vector
from dragonff.ops.dff_exporter import export_dff
from dragonff.gtaLib import dff
import struct
def load(path):
 opts=dict(file_name=str(path),txd_images={},image_ext='png',connect_bones=False,use_mat_split=False,remove_doubles=False,create_backfaces=False,group_materials=False,import_normals=True,materials_naming='TEX')
 import_dff(opts)
 bpy.context.view_layer.update()
def point(p):
 return [round(c,7) for c in p]
for o in list(bpy.data.objects): bpy.data.objects.remove(o,do_unlink=True)
orig=work/'original/firetruk.dff'
load(orig)
inside=bpy.data.objects['interiormain']
before=set(bpy.data.objects)
load(term/'cad_terminal_off.dff')
terminal,=set(bpy.data.objects)-before
mount=(Matrix.Translation(Vector((.414,3.345,.879))) @
       Matrix.Rotation(math.radians(35),4,'Z') @
       Matrix.Rotation(math.radians(-12),4,'X') @ Matrix.Scale(.72,4))
terminal.matrix_world=mount @ terminal.matrix_world
bpy.context.view_layer.update()
screen={}
keys=[]
for mat in terminal.data.materials:
 for node in mat.node_tree.nodes:
  if node.type=='TEX_IMAGE' and node.image:
   if node.image.name.startswith('cad_screen'):
    node.image.name='lsfd_mdt_screen.png'
   elif node.image.name.startswith('cad_body'):
    node.image.name='lsfd_mdt_body.png'
for poly in terminal.data.polygons:
 if terminal.data.materials[poly.material_index].name.startswith('cad_screen'):
  for index in poly.loop_indices:
   loop=terminal.data.loops[index]
   uv=terminal.data.uv_layers.active.data[index].uv
   p=terminal.matrix_world @ terminal.data.vertices[loop.vertex_index].co
   screen[tuple(round(v,6) for v in uv)]=point(p)
print('SCREEN',screen)
(work/'screen.json').write_text(json.dumps([{'uv':uv,'point':p} for uv,p in screen.items()],indent=2))
bm=bmesh.new()
bm.from_mesh(inside.data)
old=[f for f in bm.faces if inside.data.materials[f.material_index].name.startswith(('cad screen1','screen off','i_computer_co_012_2'))]
assert len(old)==880
bmesh.ops.delete(bm,geom=old,context='FACES')
bm.to_mesh(inside.data)
bm.free()
bpy.ops.object.select_all(action='DESELECT')
terminal.select_set(True)
inside.select_set(True)
bpy.context.view_layer.objects.active=inside
bpy.ops.object.join()
inside.select_set(True)
assert len(inside.data.polygons)==24992-880+490
version=import_dff.__globals__['dff_importer'].version
original_model=dff.dff()
original_model.load_file(str(orig))
print('RW',hex(original_model.rw_version),'MATRIX',inside.matrix_world)
export_dff(dict(selected=True,export_frame_names=True,exclude_geo_faces=False,mass_export=False,
 preserve_positions=True,preserve_rotations=True,directory=str(work),version=original_model.rw_version,
 export_coll=False,coll_ext_type='COLL',apply_coll_trans=False,from_outliner=False,file_name=str(work/'interior.dff')))
