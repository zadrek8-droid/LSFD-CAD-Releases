"""Move the rear lamp faces from cab_shell_449 to the existing articulation."""
from collections import defaultdict
from pathlib import Path
from struct import iter_unpack, pack, unpack_from
import shutil
import sys

import bmesh
import bpy
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).parent))
from rw import chunks, join
from articulate_544 import payload


def rear(ys):
    sides = {y < -10 for y in ys}
    assert len(sides) == 1, "Lamp plane crosses a face"
    return sides.pop()


def split_geometry(geometry):
    mesh, materials, extensions = chunks(geometry[2])
    fmt, triangles, count, morphs = unpack_from("<4I",mesh[2])
    assert fmt == 0x10076 and morphs == 1
    start = 16 + count*8
    end = start + triangles*8
    vertices = list(iter_unpack("<3f",mesh[2][end+24:end+24+count*12]))
    faces = [[], []]
    for b,a,material,c in iter_unpack("<4H",mesh[2][start:end]):
        faces[rear(vertices[i][1] for i in (a,b,c))].append((b,a,material,c))
    binmesh, = chunks(extensions[2])
    assert binmesh[0] == 0x50e and unpack_from("<I",binmesh[2])[0] == 0
    for group in faces:
        assert group
        batches = defaultdict(list)
        for b,a,material,c in group:
            batches[material].extend((a,b,c))
        bins = pack("<3I",0,len(batches),len(group)*3)
        for material, indices in sorted(batches.items()):
            bins += pack("<2I",len(indices),material) + pack(f"<{len(indices)}I",*indices)
        raw = pack("<4I",fmt,len(group),count,morphs) + mesh[2][16:start]
        raw += b"".join(pack("<4H",*face) for face in group) + mesh[2][end:]
        yield payload(geometry,join([payload(mesh,raw),materials,
                                     payload(extensions,join([payload(binmesh,bins)]))]))
    print(f"DFF lamp split: {len(faces[0])} tractor triangles, {len(faces[1])} rear triangles")


def patch_dff(source, target):
    root, = chunks(source.read_bytes())
    header, frames, geometries, *rest = chunks(root[2])
    data, *extensions = chunks(frames[2])
    rows = list(iter_unpack("<12fii",data[2][4:]))
    names = {value.split(b"\0")[0].decode(): i for i, extension in enumerate(extensions)
             for kind, _, value in chunks(extension[2]) if kind == 0x253f2fe}
    shell, pivot = names["cab_shell_449"], names["tiller_kingpin"]
    world = []
    for row in rows:
        local = Matrix((row[:3],row[3:6],row[6:9])).transposed().to_4x4()
        local.translation = row[9:12]
        world.append(world[row[12]] @ local if row[12] >= 0 else local)
    assert world[shell] == Matrix.Identity(4)
    local = world[pivot].inverted() @ world[shell]
    axes = [x for column in local.to_3x3().transposed() for x in column]
    new_frame = len(rows)
    new_data = pack("<I",new_frame+1) + data[2][4:]
    new_data += pack("<12fii",*axes,*local.translation,pivot,0)
    extension = (3,frames[1],join([(0x253f2fe,frames[1],b"tiller_lamp_inserts")]))
    frames = payload(frames,join([payload(data,new_data),*extensions,extension]))

    geom_header, *geometry = chunks(geometries[2])
    for index, item in enumerate(rest):
        if item[0] != 20:
            continue
        atomic, *plugins = chunks(item[2])
        frame, mesh, flags, reserved = unpack_from("<4I",atomic[2])
        if frame == shell:
            front, back = split_geometry(geometry[mesh])
            geometry[mesh] = front
            new_atomic = payload(atomic,pack("<4I",new_frame,len(geometry),flags,reserved))
            geometry.append(back)
            rest.insert(index+1,payload(item,join([new_atomic,*plugins])))
            break
    else:
        raise ValueError("Missing cab_shell_449 atomic")
    geometries = payload(geometries,join([payload(geom_header,pack("<I",len(geometry))),*geometry]))
    header = payload(header,pack("<I",unpack_from("<I",header[2])[0]+1)+header[2][4:])
    target.write_bytes(join([payload(root,join([header,frames,geometries,*rest]))]))


def patch_blend(source, target):
    bpy.ops.wm.open_mainfile(filepath=str(source))
    shell = bpy.context.scene.objects["cab_shell_449"]
    back = shell.copy()
    back.data = shell.data.copy()
    shell.users_collection[0].objects.link(back)
    back.name = "tiller_lamp_inserts"
    original = shell.matrix_world.copy()
    back.parent = bpy.context.scene.objects["tiller_kingpin"]
    back.matrix_world = original
    for obj, keep in ((shell,False),(back,True)):
        mesh = bmesh.new()
        mesh.from_mesh(obj.data)
        rejected = [face for face in mesh.faces
                    if rear((original @ vert.co).y for vert in face.verts) != keep]
        assert 0 < len(rejected) < len(mesh.faces)
        bmesh.ops.delete(mesh,geom=rejected,context="FACES")
        mesh.to_mesh(obj.data)
        mesh.free()
    bpy.ops.wm.save_as_mainfile(filepath=str(target))


if __name__ == "__main__":
    source, target = (Path(path).resolve() for path in sys.argv[sys.argv.index("--")+1:])
    assert source != target
    target.mkdir(parents=True, exist_ok=True)
    patch_dff(source / "firela.dff",target / "firela.dff")
    patch_blend(source / "ladder.blend",target / "ladder.blend")
    shutil.copyfile(source / "firela.txd",target / "firela.txd")
