"""Assemble the supplied LSFD cab and rear in one GTA SA Firetruck LA clump."""
import argparse
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
from struct import pack as fields, unpack_from

from aerial import world
from base import dff, np, read
from gtaLib import col
from rw import chunks, join, pack


def replace_children(chunk, children):
    return chunk[0], chunk[1], join(children)


class Vehicle:
    def __init__(self, path):
        self.model = read(str(path))
        self.root, = chunks(path.read_bytes())
        self.parts = chunks(self.root[2])
        self.frames = chunks(self.parts[1][2])
        self.geometry = chunks(self.parts[2][2])[1:]
        self.atomics = [item for item in self.parts if item[0] == 20]

    def frame(self, name):
        return next(i for i, frame in enumerate(self.model.frame_list) if frame.name == name)

    def vertices(self, name):
        index = self.frame(name)
        geometry = next(a.geometry for a in self.model.atomic_list if a.frame == index)
        transform = world(self.model, index)
        return np.array(self.model.geometry_list[geometry].vertices) @ transform[:3, :3].T + transform[:3, 3]


def native(path):
    textures = {}
    root, = chunks(path.read_bytes())
    for entry in chunks(root[2]):
        if entry[0] != 21:
            continue
        data = chunks(entry[2])[0][2]
        name = data[8:40].split(b'\0')[0].decode('latin1').lower()
        if name in textures and textures[name] != entry:
            raise ValueError(f"Conflicting source texture {name} in {path.name}")
        textures[name] = entry
    return root, textures


class Textures:
    def __init__(self, shared):
        self.shared = shared
        self.entries = {}
        self.payloads = {}

    def use(self, name, source, reserved=None):
        key = name.lower()
        if not key:
            return name
        item = source.get(key) or self.shared.get(key)
        if not item:
            raise ValueError(f"Missing texture {name}")
        parts = chunks(item[2])
        kind, version, data = parts[0]
        # Ignore only the lookup name. Raster flags, alpha, mips and masks
        # participate in deduplication and are carried over byte-for-byte.
        digest = sha256(data[:8] + data[40:] + join(parts[1:])).digest()
        if digest in self.payloads and reserved is None:
            return self.payloads[digest]
        alias = reserved or key
        if alias in self.entries:
            if self.entries[alias][0] == digest:
                return alias
            alias = "fl_" + digest.hex()[:20]
        parts[0] = kind, version, data[:8] + alias.encode('latin1').ljust(32, b'\0') + data[40:]
        self.entries[alias] = digest, replace_children(item, parts)
        self.payloads.setdefault(digest, alias)
        return alias

    def geometry(self, item, source):
        def edit(chunk):
            kind, version, blob = chunk
            if kind == 6:
                children = chunks(blob)
                for i in (1, 2):
                    k, v, field = children[i]
                    assert k == 2
                    name = field.split(b'\0')[0].decode('latin1')
                    if not name:
                        continue
                    lookup = name.lower()
                    reserved = lookup if lookup in ('cad_a3', 'vehiclelights128', 'xvehicleenv128') else None
                    name = self.use(name, source, reserved)
                    value = name.encode('latin1') + b'\0'
                    children[i] = k, v, value + b'\0' * (-len(value) % 4)
                return replace_children(chunk, children)
            if kind == 288:
                # MatFX slots include unchunked options followed by optional
                # texture chunks. Keep the option bytes and update each lookup.
                offset = 4
                result = bytearray(blob[:offset])

                def slot(size):
                    nonlocal offset
                    options = blob[offset:offset + size]
                    result.extend(options)
                    offset += size
                    if unpack_from('<I', options, size - 4)[0]:
                        length = unpack_from('<I', blob, offset + 4)[0] + 12
                        texture, = chunks(blob[offset:offset + length])
                        assert texture[0] == 6
                        result.extend(pack(*edit(texture)))
                        offset += length

                for _ in range(2):
                    effect = unpack_from('<I', blob, offset)[0]
                    result.extend(blob[offset:offset + 4])
                    offset += 4
                    if effect == 1:
                        slot(8)
                        slot(4)
                    elif effect in (2, 4):
                        slot(12)
                    elif effect not in (0, 5):
                        raise ValueError(f"Unsupported MatFX slot {effect}")
                assert offset == len(blob)
                return kind, version, bytes(result)
            if kind == 39056118:
                name = blob[4:28].split(b'\0')[0].decode('latin1')
                if name:
                    alias = self.use(name, source)
                    if len(alias) >= 24:
                        raise ValueError(f"Specular texture name too long: {alias}")
                    return kind, version, blob[:4] + alias.encode('latin1').ljust(24, b'\0') + blob[28:]
            if kind in (15, 8, 7, 3):
                return replace_children(chunk, [edit(child) for child in chunks(blob)])
            return chunk
        return edit(item)

    def save(self, template, path):
        root = chunks(template)[0]
        header, *rest = chunks(root[2])
        assert header[0] == 1
        count = len(self.entries)
        entries = [entry for _, entry in self.entries.values()]
        header = header[0], header[1], fields('<H', count) + header[2][2:]
        path.write_bytes(join([replace_children(root, [header, *entries, *(c for c in rest if c[0] != 21)])]))


def collision(cab, rear, shift):
    col.Sections.init_sections(3)
    body = col.ColModel()
    body.version = 3
    body.model_name = 'firela'
    body.model_id = 544
    surface = col.TSurface(0, 0, 0, 0)
    pieces = [cab.vertices('bodyshell'), rear.vertices('bodyshell') + shift]
    for vertices, divisions in zip(pieces, (3, 6)):
        cuts = np.linspace(vertices[:, 1].min(), vertices[:, 1].max(), divisions + 1)
        for start, end in zip(cuts[:-1], cuts[1:]):
            points = vertices[(vertices[:, 1] >= start) & (vertices[:, 1] <= end)]
            lo, hi = points.min(0), points.max(0)
            lo[1], hi[1] = start, end
            body.boxes.append(col.TBox(tuple(lo), tuple(hi), surface))
    vertices = np.vstack(pieces + [cab.vertices('bumper_f')])
    lo, hi = vertices.min(0), vertices.max(0)
    center = (lo + hi) / 2
    body.bounds = col.TBounds(tuple(lo), tuple(hi), tuple(center), np.linalg.norm(hi - center))
    model = col.coll()
    model.models = [body]
    return model.write_memory()


def assemble(source, generic_txd, output):
    cab = Vehicle(source / 'lafdcab.dff')
    rear = Vehicle(source / 'lafdtiller.dff')
    assert cab.root[1] == rear.root[1]
    version = cab.root[1]
    dff.Sections.library_id = version

    _, cab_textures = native(source / 'lafdcab.txd')
    _, rear_textures = native(source / 'lafdtiller.txd')
    _, shared = native(generic_txd)
    textures = Textures(shared)
    frames, geometries, atomics = [], [], []
    hinge = np.array(cab.model.frame_list[cab.frame('attach_female')].position)
    pin = np.array(rear.model.frame_list[rear.frame('attach_male')].position)

    def frame(template, name, parent, position=None):
        index = len(frames)
        node = deepcopy(template)
        node.name, node.parent = name, parent
        if position is not None:
            node.position = dff.Vector(*map(float, position))
        frames.append(node)
        return index

    def copy(vehicle, names, parents, lookup, source_textures, excluded=()):
        for i, node in enumerate(vehicle.model.frame_list[1:], 1):
            if i in excluded or node.parent not in lookup:
                continue
            parent = parents.get(i, lookup[node.parent])
            lookup[i] = frame(node, names.get(node.name, node.name), parent)
        for item in vehicle.atomics:
            children = chunks(item[2])
            record = children[0][2]
            source_frame, geometry = unpack_from('<II', record)
            if source_frame not in lookup:
                continue
            target = len(geometries)
            geometries.append(textures.geometry(vehicle.geometry[geometry], source_textures))
            children[0] = 1, children[0][1], fields('<II', lookup[source_frame], target) + record[8:]
            atomics.append(replace_children(item, children))

    template = cab.model.frame_list[0]
    root = frame(template, 'firela', -1)
    chassis = frame(template, 'chassis_dummy', root)
    cab_map = {0: chassis}
    cab_names = {
        'bodyshell': 'chassis', 'wheel_lf': 'wheel_lf_dummy', 'wheel_rf': 'wheel_rf_dummy',
        'wheel_lr': 'cad_axle_l', 'wheel_rr': 'cad_axle_r',
        'door_dside_f': 'door_lf_dummy', 'door_pside_f': 'door_rf_dummy',
        'door_dside_r': 'door_lr_dummy', 'door_pside_r': 'door_rr_dummy',
        'bumper_f': 'bump_front_dummy', 'windscreen_f': 'windscreen_dummy',
    }
    copy(cab, cab_names,
         {cab.frame(n): root for n in ('wheel_lf', 'wheel_rf')},
         cab_map, cab_textures, excluded={cab.frame('extra_7')})

    # SA associates damageable atomics with the _ok child of the named dummy.
    for source_name in ('door_dside_f', 'door_pside_f', 'door_dside_r',
                        'door_pside_r', 'bumper_f', 'windscreen_f'):
        dummy = cab_map[cab.frame(source_name)]
        name = cab_names[source_name].replace('_dummy', '_ok')
        child = frame(template, name, dummy)
        for i, item in enumerate(atomics):
            parts = chunks(item[2])
            kind, ver, record = parts[0]
            if unpack_from('<I', record)[0] == dummy:
                parts[0] = kind, ver, fields('<I', child) + record[4:]
                atomics[i] = replace_children(item, parts)

    rear_hinge = frame(template, 'cad_hitch', chassis, hinge)
    rear_base = frame(template, 'cad_rearbase', rear_hinge, -pin)
    rear_names = {node.name: 'r_' + node.name for node in rear.model.frame_list[1:]
                  if not node.name.startswith('cad_')}
    rear_names.update(wheel_lr='wheel_lb_dummy', wheel_rr='wheel_rb_dummy',
                      bodyshell='rear_chassis')
    rear_map = {0: rear_base}
    copy(rear, rear_names, {}, rear_map, rear_textures)

    # Populate the named stock GTA SA dummies at positions from the supplied cab/rear.
    for name, vehicle, source_name, parent in (
        ('headlights', cab, 'headlight_r', root),
        ('taillights', rear, 'r_brakelight_r', rear_base),
        ('engine', cab, 'headlight_r', root),
        ('petrolcap', cab, 'petroltank', root),
        ('ped_frontseat', cab, 'seat_pside_f', chassis),
    ):
        idx = vehicle.frame(source_name.removeprefix('r_'))
        xyz = world(vehicle.model, idx)[:3, 3]
        if name == 'engine':
            xyz = (0, xyz[1] - .65, xyz[2])
        frame(template, name, parent, xyz)

    # A wheel atomic can be shared by frames on either side without copying data.
    for mapping, model, left, right, spin in (
        (cab_map, cab, 'wheel_lf', 'wheel_rf', 'wheel'),
        (cab_map, cab, 'wheel_lr', 'wheel_rr', 'cad_tire'),
        (rear_map, rear, 'wheel_lr', 'wheel_rr', 'rear_tire'),
    ):
        l, r = mapping[model.frame(left)], mapping[model.frame(right)]
        left_wheel = frame(template, spin + '_l', l)
        right_wheel = frame(template, spin, r)
        frames[right_wheel].rotation_matrix = dff.Matrix(
            dff.Vector(-1, 0, 0), dff.Vector(0, -1, 0), dff.Vector(0, 0, 1))
        for i, item in enumerate(atomics):
            parts = chunks(item[2])
            kind, ver, record = parts[0]
            if unpack_from('<I', record)[0] == l:
                parts[0] = kind, ver, fields('<I', left_wheel) + record[4:]
                atomics[i] = replace_children(item, parts)
                parts[0] = kind, ver, fields('<I', right_wheel) + record[4:]
                atomics.append(replace_children(item, parts))
                break
        else:
            raise ValueError(f"Missing wheel atomic {left}")

    frame_list = [pack(1, version, fields('<I', len(frames)) +
                       b''.join(n.header_to_mem() for n in frames))]
    frame_list.extend(n.extensions_to_mem() for n in frames)
    clump_header = fields('<I', len(atomics)) + cab.parts[0][2][4:]
    output.mkdir(parents=True, exist_ok=True)
    blob = pack(1, version, clump_header) + pack(14, version, b''.join(frame_list))
    blob += pack(26, version, pack(1, version, fields('<I', len(geometries))) + join(geometries))
    blob += join(atomics) + pack(3, version, pack(0x253F2FA, version, collision(cab, rear, hinge - pin)))
    (output / 'firela.dff').write_bytes(pack(16, version, blob))
    textures.save((source / 'lafdcab.txd').read_bytes(), output / 'firela.txd')
    print(f"Firetruck LA: {len(frames)} frames, {len(atomics)} atomics, {len(textures.entries)} textures")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('vehicle_txd', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    assemble(args.source, args.vehicle_txd, args.output)
