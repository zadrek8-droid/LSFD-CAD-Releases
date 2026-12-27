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
s.render.resolution_x=1200;s.render.resolution_y=520
render('stowed',(0,0,1),(-20,1,6),17)
render('console',(-1.15,5.05,2.6),(-.4,2,1),2.6)
for o in s.objects:
 if o.name.startswith('cad_'):print('PART',o.name,o.parent.name if o.parent else '',list(o.location))
for n in ['boom','turn']:bpy.data.objects['cad_'+n].rotation_mode='XYZ'
import math
rams=[]
for label in ['L','R']:
 shell=bpy.data.objects['cad_cyl'+label];rod=bpy.data.objects['cad_ram'+label]
 shell.rotation_mode='XYZ'
 rams.append((shell,rod,rod.location.copy()))
for a in [0.5,1]:
 for n in ['mid','tip']:bpy.data.objects['cad_'+n].location.y=-5*a
 bpy.data.objects['cad_boom'].rotation_euler.x=-.65*a
 bpy.data.objects['cad_turn'].rotation_euler.z=.48*a
 for shell,rod,v in rams:
  hinge=bpy.data.objects['cad_boom']
  target=hinge.location+hinge.rotation_euler.to_matrix()@(v+shell.location-hinge.location)-shell.location
  shell.rotation_euler.x=math.atan2(target.z,target.y)-math.atan2(v.z,v.y)
  rod.location=v.normalized()*target.length
  assert (shell.rotation_euler.to_matrix()@rod.location-target).length<1e-4
 for side,k in zip('LR',[-1,1]):
  bpy.data.objects['cad_arm'+side].location.x+=k*.48
  bpy.data.objects['cad_foot'+side].location.z-=.1
 render('deployed'+str(a),(1,-2,5.8),(-24,-5,10),36)
s.render.resolution_y=760
render('raised',(2,-2,6.4),(-24,-5,9),30)
