"""Export the Firela outrigger rig without reserializing unrelated RW chunks."""
from collections import defaultdict
from math import dist
from pathlib import Path
from struct import iter_unpack, pack as fields, unpack_from
import sys

from rw import chunks, join


def body(chunk, payload):
    return (*chunk[:2], payload)


def split_geometry(chunk, feet):
    mesh, materials, plugins = chunks(chunk[2])
    fmt, triangle_count, count, morphs = unpack_from('<4I', mesh[2])
    assert fmt == 0x10076 and morphs == 1
    uv_end = 16 + count * 8
    morph = uv_end + triangle_count * 8
    start = morph + 24
    end = start + count * 12
    assert len(mesh[2]) == end + count * 12
    vertices = list(iter_unpack('<3f', mesh[2][start:end]))
    triangles = list(iter_unpack('<4H', mesh[2][uv_end:morph]))

    # The two bodies share their material across the center seam. Classify
    # welded islands as a whole so the triangles crossing X=0 stay on one arm.
    links = defaultdict(set)
    keys = [tuple(round(v, 5) for v in point) for point in vertices]
    for b, a, _, c in triangles:
        group = {keys[a], keys[b], keys[c]}
        for key in group:
            links[key].update(group)
    sides = {}
    for key in links:
        if key in sides:
            continue
        island = {key}
        stack = [key]
        while stack:
            fresh = links[stack.pop()] - island
            island.update(fresh)
            stack.extend(fresh)
        side = int(sum(point[0] for point in island) > 0)
        sides.update(dict.fromkeys(island, side))
    assert len(sides) == (464 if feet else 200)

    binmesh, = chunks(plugins[2])
    assert binmesh[0] == 0x50e and unpack_from('<I', binmesh[2])[0] == 0
    result = []
    for side in range(2):
        selected = [t for t in triangles if sides[keys[t[0]]] == side]
        ids = sorted({i for b,a,_,c in selected for i in (a,b,c)})
        remap = {old: new for new, old in enumerate(ids)}
        center = tuple((min(vertices[i][axis] for i in ids) +
                        max(vertices[i][axis] for i in ids)) / 2 for axis in range(3))
        radius = max(dist(center, vertices[i]) for i in ids)
        material_faces = defaultdict(list)
        for b,a,m,c in selected:
            material_faces[m].extend([remap[a], remap[b], remap[c]])
        binary = fields('<3I', 0, len(material_faces), len(selected)*3)
        for material, indices in sorted(material_faces.items()):
            binary += fields('<2I', len(indices), material) + fields(f'<{len(indices)}I', *indices)
        payload = fields('<4I', fmt, len(selected), len(ids), morphs)
        payload += b''.join(mesh[2][16+i*8:24+i*8] for i in ids)
        payload += b''.join(fields('<4H', remap[b],remap[a],m,remap[c]) for b,a,m,c in selected)
        payload += fields('<4f', *center, radius) + mesh[2][morph+16:start]
        payload += b''.join(mesh[2][start+i*12:start+(i+1)*12] for i in ids)
        payload += b''.join(mesh[2][end+i*12:end+(i+1)*12] for i in ids)
        result.append(body(chunk, join([body(mesh,payload), materials,
                                        body(plugins,join([body(binmesh,binary)]))])))
    return result


def export(source, output):
    root, = chunks(source.read_bytes())
    header, frame_list, geometry_list, *rest = chunks(root[2])
    frame_header, *extensions = chunks(frame_list[2])
    geometry_header, *geometry = chunks(geometry_list[2])
    rows = list(iter_unpack('<12fii', frame_header[2][4:]))
    names = {value.split(b'\0')[0].decode(): i for i, extension in enumerate(extensions)
             for kind, _, value in chunks(extension[2]) if kind == 0x253f2fe}
    base = names['outrigger_pack']
    feet = names['outrigger_feet']
    identity = (1,0,0,0,1,0,0,0,1)

    def name_frame(name):
        return (3, frame_list[1], join([(0x253f2fe, frame_list[1], name.encode())]))

    def add_frame(name, parent, position):
        index = len(rows)
        rows.append((*identity,*position,parent,0))
        extensions.append(name_frame(name))
        return index

    extensions[base] = name_frame('outrigger_base')
    # Piston center in outrigger_feet coordinates, with origins at the
    # housing centerline. Mesh frames compensate to retain the rest pose.
    feet_pos = rows[feet][9:12]
    pivots = [(-1.1445, -.004, .328), (1.1535, -.004, .328)]
    arms, shoes = [], []
    for suffix, pivot in zip(('l','r'), pivots):
        p = tuple(a+b for a,b in zip(feet_pos,pivot))
        slide = add_frame('outrigger_slide_'+suffix,base,p)
        jack = add_frame('outrigger_jack_'+suffix,slide,(0,0,0))
        arms.append(add_frame('outrigger_arm_'+suffix,slide,tuple(-x for x in p)))
        shoes.append(add_frame('outrigger_shoe_'+suffix,jack,tuple(-x for x in pivot)))

    atomics = 0
    result = []
    for item in rest:
        if item[0] != 20:
            result.append(item)
            continue
        atomic, *extra = chunks(item[2])
        frame, index, flags, reserved = unpack_from('<4I',atomic[2])
        if frame not in (base, feet):
            result.append(item)
            continue
        pieces = split_geometry(geometry[index], frame == feet)
        for side, part in enumerate(pieces):
            target = (shoes if frame == feet else arms)[side]
            if side == 0:
                target_index = index
                geometry[index] = part
            else:
                target_index = len(geometry)
                geometry.append(part)
            result.append(body(item,join([body(atomic,fields('<4I',target,target_index,flags,reserved)),*extra])))
        atomics += 1
    assert atomics == 2
    frame_data = fields('<I',len(rows)) + b''.join(fields('<12fii',*row) for row in rows)
    output.write_bytes(join([body(root, join([
        body(header, fields('<I', unpack_from('<I',header[2])[0]+atomics)+header[2][4:]),
        body(frame_list, join([body(frame_header,frame_data),*extensions])),
        body(geometry_list,join([body(geometry_header,fields('<I',len(geometry))),*geometry])),
        *result]))]))


if __name__ == '__main__':
    export(*map(Path,sys.argv[1:]))
