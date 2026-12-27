import bpy, sys, json, os
from pathlib import Path
dragon = Path(os.environ['APPDATA']) / 'Blender Foundation/Blender/5.2/extensions/user_default'
sys.path.insert(0,str(dragon))
import dragonff
dragonff.register()
from dragonff.ops.dff_importer import import_dff; import csv
for path in [Path(sys.argv[-1]).resolve()]:
    for o in list(bpy.data.objects): bpy.data.objects.remove(o,do_unlink=True)
    imported=import_dff(dict(file_name=str(path),txd_images={},image_ext='png',connect_bones=False,
       use_mat_split=False,remove_doubles=False,create_backfaces=False,group_materials=False,
       import_normals=True,materials_naming='TEX'))
    bpy.context.view_layer.update()
from mathutils import Vector
s=bpy.context.scene
s.render.engine='CYCLES';s.cycles.samples=3;s.cycles.use_denoising=True
s.render.resolution_x=900;s.render.resolution_y=900;s.render.resolution_percentage=100
s.world.color=(.55,.55,.55)
s.world.use_nodes=True
s.world.node_tree.nodes.get('Background').inputs[0].default_value=(.7,.7,.7,1)
for o in list(s.objects):
 if o.type!='MESH':continue
 if o.name.startswith('pump_'):print('FRAME',o.name,o.matrix_world.translation)
 for slot in o.material_slots:
  mat=slot.material
  if not mat:continue
  name=mat.name.split('.')[0]
  mat.use_nodes=True;nodes=mat.node_tree.nodes;nodes.clear()
  bs=nodes.new('ShaderNodeBsdfPrincipled');out=nodes.new('ShaderNodeOutputMaterial');link=mat.node_tree.links.new
  link(bs.outputs[0],out.inputs[0]);bs.inputs[0].default_value=mat.diffuse_color
  fn=Path(name+'.png')
  if fn.exists():
   t=nodes.new('ShaderNodeTexImage');t.image=bpy.data.images.load(str(fn.resolve()),check_existing=True);link(t.outputs[0],bs.inputs[0])
  if name=='cad_chrome':bs.inputs['Metallic'].default_value=.7
bpy.ops.object.camera_add();c=s.camera=bpy.context.object;c.data.type='ORTHO'
def render(name,at,shift,size):
 c.location=Vector(at)+Vector(shift);c.rotation_euler=(-Vector(shift)).to_track_quat('-Z','Y').to_euler();c.data.ortho_scale=size
 s.render.filepath=str(Path(name+'.png').resolve());bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(path.with_suffix('.blend')))
for sign,name in [(-1,'left'),(1,'right')]:render(name,(sign*.87,-.14,.18),(sign*3,.08,.08),1.6)
s.world.node_tree.nodes.get('Background').inputs[1].default_value=.045
for m in bpy.data.materials:
 if m.name.startswith(('cad_gauges','cad_panels')) and m.node_tree:
  bs=next((n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED'),None)
  im=next((n for n in m.node_tree.nodes if n.type=='TEX_IMAGE'),None)
  if bs and im:
   m.node_tree.links.new(im.outputs[0],bs.inputs['Emission Color'])
   bs.inputs['Emission Strength'].default_value=.6
render('night',(-.87,-.14,.18),(-3,.08,.08),1.6)
