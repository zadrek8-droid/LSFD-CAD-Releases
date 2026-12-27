"""Append DragonFF cab fixtures without reserializing the existing vehicle."""
import argparse
import importlib
import json
from pathlib import Path
import struct

rw = importlib.import_module("compose-engine11")
NAMES = {"light_night", "light_night2", "light_night3", "light_night4", "light_night5"}


def group(section):
    header, *entries = rw.chunks(section[2])
    count, = struct.unpack_from("<I", header[2])
    return header, count, entries


def with_count(header, count, suffix=b""):
    return (*header[:2], struct.pack("<I", count) + suffix)


def unique(rows, kind):
    row, = (row for row in rows if row[0] == kind)
    return row


def frame_name(extension):
    return next((payload.decode("ascii", errors="replace").rstrip("\0")
                 for kind, _, payload in rw.chunks(extension[2]) if kind == 0x253F2FE), "")


def compose(original, fixtures):
    old, = rw.chunks(original)
    new, = rw.chunks(fixtures)
    if old[:2] != new[:2] or old[0] != 16:
        raise ValueError("RenderWare clump format mismatch")
    sections = rw.chunks(old[2])
    added = rw.chunks(new[2])
    frame_list = unique(sections, 14)
    imported_frames = unique(added, 14)
    frame_header, frame_count, frame_extensions = group(frame_list)
    new_header, new_count, extensions = group(imported_frames)
    old_names = [frame_name(extension) for extension in frame_extensions]
    new_names = [frame_name(extension) for extension in extensions]
    if len(new_names) != 6 or set(new_names) != NAMES | {"cab_led_fixtures"}:
        raise ValueError(f"Unexpected fixture frame names: {new_names}")
    if set(new_names).intersection(old_names):
        raise ValueError("Fixture frame name collision")
    fixture_index = new_names.index("cab_led_fixtures")
    frames = bytearray(new_header[2][4:])
    if len(frames) != 56 * new_count:
        raise ValueError("Invalid fixture frame list")
    for index, name in enumerate(new_names):
        offset = 56 * index
        matrix = struct.unpack_from("<12f", frames, offset)
        if name in NAMES and (abs(matrix[5] + 1) > 1e-5 or not 1.48 < matrix[11] < 1.52):
            raise ValueError(f"Expected downward-facing cab dummy: {name} {matrix}")
        parent = old_names.index("chassis_dummy") if index == fixture_index else frame_count + fixture_index
        struct.pack_into("<i", frames, offset + 48, parent)
    final_frames = (*frame_list[:2], rw.join([
        with_count(frame_header, frame_count + new_count, frame_header[2][4:] + frames),
        *frame_extensions, *extensions,
    ]))

    geometry = unique(sections, 26)
    geo_header, geo_count, geometries = group(geometry)
    _, _, new_geometries = group(unique(added, 26))
    lamp_geometry, = new_geometries
    if not any(b"lsfd_mdt_screen\0" in row[2] for row in geometries):
        raise ValueError("Expected current Engine 11 interior with MDT")
    _, materials, *_ = rw.chunks(lamp_geometry[2])
    _, _, material_chunks = group(materials)
    tagged = {}
    for material in material_chunks:
        info, *rest = rw.chunks(material[2])
        for texture, color in (("cab_led_white", bytes((0, 16, 255, 255))),
                               ("cab_led_red", bytes((255, 8, 128, 255)))):
            if texture.encode() + b"\0" in material[2]:
                if info[2][4:8] != color:
                    raise ValueError(f"Unexpected marker color for {texture}: {info[2][4:8].hex()}")
                tagged[texture] = color
    if len(tagged) != 2:
        raise ValueError("Missing textured lens materials")
    final_geometry = (*geometry[:2], rw.join([
        with_count(geo_header, geo_count + 1), *geometries, lamp_geometry
    ]))

    atom = unique(added, 20)
    atom_header, *atom_extensions = rw.chunks(atom[2])
    old_frame, old_geometry, _, _ = struct.unpack("<4I", atom_header[2])
    if (old_frame, old_geometry) != (fixture_index, 0):
        raise ValueError("Fixture atomic references unexpected geometry")
    final_atom = (*atom[:2], rw.join([
        (*atom_header[:2], struct.pack("<II", frame_count + old_frame, geo_count) + atom_header[2][8:]),
        *atom_extensions,
    ]))
    clump_header = unique(sections, 1)
    atomic_count, = struct.unpack_from("<I", clump_header[2])
    sections[sections.index(clump_header)] = with_count(clump_header, atomic_count + 1, clump_header[2][4:])
    sections[sections.index(frame_list)] = final_frames
    sections[sections.index(geometry)] = final_geometry
    last_atomic = max(i for i, row in enumerate(sections) if row[0] == 20)
    sections.insert(last_atomic + 1, final_atom)
    return rw.pack(*old[:2], rw.join(sections))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dff", type=Path)
    parser.add_argument("fixtures", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("config", type=Path, help="Existing Engine 11 407.jsonc")
    parser.add_argument("merged", type=Path)
    args = parser.parse_args()
    config = json.loads(args.config.read_text(encoding="utf-8-sig"))
    lights = config.setdefault("lights", {})
    if NAMES.intersection(lights):
        raise ValueError("Existing night lamp configuration would be overwritten")
    for name in sorted(NAMES):
        rgb = (104, 13, 8) if name == "light_night2" else (139, 129, 111)
        red, green, blue = rgb
        lights[name] = {"corona": {
            "size": 0, "color": {"red": red, "green": green, "blue": blue, "alpha": 0},
        }}
    result = compose(args.dff.read_bytes(), args.fixtures.read_bytes())
    args.output.write_bytes(result)
    args.merged.parent.mkdir(parents=True, exist_ok=True)
    args.merged.write_text(json.dumps(config, indent=4, ensure_ascii=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
