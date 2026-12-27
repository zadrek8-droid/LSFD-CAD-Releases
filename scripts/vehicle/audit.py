import bpy, sys, json, os
from pathlib import Path
dragon = Path(os.environ['APPDATA']) / 'Blender Foundation/Blender/5.2/extensions/user_default'
sys.path.insert(0,str(dragon))
import dragonff
dragonff.register()
from dragonff.ops.dff_importer import import_dff
work=Path(os.environ['LSFD_VEHICLE_WORK'])
term=Path(os.environ['LSFD_TERMINAL_SOURCE'])
def scan():
    return [dict(name=o.name, parent=o.parent.name if o.parent else None, type=o.type,
                 position=list(o.matrix_world.translation), bounds=[list(o.matrix_world @ __import__('mathutils').Vector(v)) for v in o.bound_box],
                 faces=len(o.data.polygons) if o.type=='MESH' else 0,
                 materials=[dict(name=s.name, textures=[n.image.name for n in s.material.node_tree.nodes if n.type=='TEX_IMAGE' and n.image] if s.material and s.material.node_tree else []) for s in o.material_slots])
            for o in bpy.context.scene.objects]
result={}
for path in [work/'original/firetruk.dff',*term.glob('*.dff')]:
    for o in list(bpy.data.objects): bpy.data.objects.remove(o,do_unlink=True)
    result[path.name] = []
    imported=import_dff(dict(file_name=str(path),txd_images={},image_ext='png',connect_bones=False,
       use_mat_split=False,remove_doubles=False,create_backfaces=False,group_materials=False,
       import_normals=True,materials_naming='TEX'))
    bpy.context.view_layer.update()
    result[path.name]=scan()
bpy.ops.wm.open_mainfile(filepath=str(term/'cad_terminal.blend'))
result['cad_terminal.blend']=scan()
(work/'blender-audit.json').write_text(json.dumps(result,indent=2))
