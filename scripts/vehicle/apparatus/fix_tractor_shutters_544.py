"""Blender background script. Arguments after -- are source and output folders."""
from pathlib import Path
from struct import iter_unpack, pack, unpack_from
import sys

import bmesh
import bpy
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).parent))
from articulate_544 import payload
from rw import chunks, join


# All three batches belong to the shutter skins and their lower trim.
# The mesh also carries independent rear lamp faces in the other batches.
TRACTOR_SLOTS = {5, 6, 7}
NEW_FRAME = "tractor_shutters"


def matrix(row):
    result = Matrix((row[:3],row[3:6],row[6:9])).transposed().to_4x4()
    result.translation = row[9:12]
    return result


def split_geometry(geometry, world):
    mesh, materials, plugins = chunks(geometry[2])
    fmt, triangle_count, count, morphs = unpack_from("<4I", mesh[2])
    assert fmt == 0x200F2 and morphs == 1
    start = 16 + count*16
    end = start + triangle_count*8
    verts = list(iter_unpack("<3f", mesh[2][end+24:end+24+count*12]))
    faces = [[], []]
    for face in iter_unpack("<4H",mesh[2][start:end]):
        b,a,slot,c = face
        tractor = slot in TRACTOR_SLOTS
        assert all((verts[i][1] + world.translation.y > -1) == tractor for i in (a,b,c))
        faces[tractor].append(face)
    assert [len(group) for group in faces] == [5314,488]
    binmesh, = chunks(plugins[2])
    flags, batches, total = unpack_from("<3I", binmesh[2])
    assert binmesh[0] == 0x50E and flags == 0 and total == triangle_count*3
    groups = [[], []]
    offset = 12
    for _ in range(batches):
        length, slot = unpack_from("<2I",binmesh[2],offset)
        limit = offset + 8 + length*4
        groups[slot in TRACTOR_SLOTS].append((length,binmesh[2][offset:limit]))
        offset = limit
    assert offset == len(binmesh[2])
    for group, batches in zip(faces,groups):
        mesh_bytes = pack("<4I",fmt,len(group),count,morphs) + mesh[2][16:start]
        mesh_bytes += b"".join(pack("<4H",*face) for face in group) + mesh[2][end:]
        bins = pack("<3I",flags,len(batches),sum(length for length,_ in batches))
        bins += b"".join(data for _,data in batches)
        yield payload(geometry,join([payload(mesh,mesh_bytes),materials,
                                     payload(plugins,join([payload(binmesh,bins)]))]))


def export_dff(source, output):
    root, = chunks(source.read_bytes())
    header, frames, geometries, *rest = chunks(root[2])
    data, *extensions = chunks(frames[2])
    rows = list(iter_unpack("<12fii",data[2][4:]))
    names = {value.split(b"\0")[0].decode(): i for i, extension in enumerate(extensions)
             for kind, _, value in chunks(extension[2]) if kind == 0x253F2FE}
    shutter, chassis = names["lights_rear"], names["chassis"]
    world = []
    for row in rows:
        parent = row[12]
        local = matrix(row)
        world.append(world[parent] @ local if parent >= 0 else local)
    local = world[chassis].inverted() @ world[shutter]
    axes = [value for axis in local.to_3x3().transposed() for value in axis]
    index = len(rows)
    frame_data = pack("<I", index+1) + data[2][4:] + pack("<12fii",*axes,*local.translation,chassis,0)
    extension = (3, frames[1], join([(0x253F2FE, frames[1], NEW_FRAME.encode("ascii"))]))
    frames = payload(frames,join([payload(data,frame_data),*extensions,extension]))

    geometry_header, *geometry = chunks(geometries[2])
    for item in rest:
        if item[0] != 20:
            continue
        atomic, *plugins = chunks(item[2])
        frame, mesh = unpack_from("<2I",atomic[2])
        if frame == shutter:
            remaining, tractor = split_geometry(geometry[mesh],world[shutter])
            geometry[mesh] = remaining
            new_atomic = payload(atomic,pack("<2I",index,len(geometry))+atomic[2][8:])
            geometry.append(tractor)
            # Keep the clump extension at the end.
            last_atomic = max(i for i, chunk in enumerate(rest) if chunk[0] == 20)
            rest.insert(last_atomic+1,payload(item,join([new_atomic,*plugins])))
            break
    else:
        raise ValueError("Missing lights_rear atomic")
    geometries = payload(geometries,join([payload(geometry_header,pack("<I",len(geometry))),*geometry]))
    header = payload(header,pack("<I",unpack_from("<I",header[2])[0]+1)+header[2][4:])
    output.write_bytes(join([payload(root,join([header,frames,geometries,*rest]))]))


def export_blend(source, output):
    bpy.ops.wm.open_mainfile(filepath=str(source))
    scene = bpy.context.scene
    original = scene.objects["lights_rear"]
    tractor = original.copy()
    tractor.data = original.data.copy()
    original.users_collection[0].objects.link(tractor)
    tractor.name = NEW_FRAME
    tractor.parent = scene.objects["chassis"]
    tractor.matrix_world = original.matrix_world.copy()
    for obj,keep in ((original,False),(tractor,True)):
        data = obj.data
        custom = [tuple(n.vector) for n in data.corner_normals] if data.has_custom_normals else []
        mesh = bmesh.new()
        mesh.from_mesh(data)
        layer = mesh.loops.layers.int.new("shutter_corner_id") if custom else None
        if custom:
            index = 0
            for face in mesh.faces:
                for loop in face.loops:
                    loop[layer] = index
                    index += 1
            assert index == len(custom)
        drop = [face for face in mesh.faces if (face.material_index in TRACTOR_SLOTS) != keep]
        assert len(drop) == (5314 if keep else 488)
        bmesh.ops.delete(mesh,geom=drop,context="FACES")
        mesh.to_mesh(data)
        mesh.free()
        if custom:
            ids = data.attributes["shutter_corner_id"]
            normals = [custom[entry.value] for entry in ids.data]
            data.attributes.remove(ids)
            data.normals_split_custom_set(normals)
    bpy.context.view_layer.update()
    assert all(abs(x-y)<1e-5 for a,b in zip(tractor.matrix_world,original.matrix_world)
               for x,y in zip(a,b))
    bpy.ops.wm.save_as_mainfile(filepath=str(output))


if __name__ == "__main__":
    source, target = (Path(path).resolve() for path in sys.argv[sys.argv.index("--")+1:])
    assert source != target
    target.mkdir(parents=True, exist_ok=True)
    export_dff(source / "firela.dff",target / "firela.dff")
    export_blend(source / "ladder.blend",target / "ladder.blend")
