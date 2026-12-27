"""Combine the DragonFF-exported interior with untouched Engine 11 chunks."""
import argparse
from pathlib import Path
import struct


def chunks(data):
    position = 0
    result = []
    while position < len(data):
        kind, size, version = struct.unpack_from("<III", data, position)
        start = position + 12
        end = start + size
        if end > len(data):
            raise ValueError("Invalid RenderWare chunk length")
        result.append((kind, version, data[start:end]))
        position = end
    return result


def pack(kind, version, data):
    return struct.pack("<III", kind, len(data), version) + data


def join(items):
    return b"".join(pack(*item) for item in items)


def compose_dff(original, replacement):
    (kind, version, data), = chunks(original)
    (edited_kind, edited_version, edited_data), = chunks(replacement)
    if (kind, version) != (16, edited_version) or edited_kind != 16:
        raise ValueError("Expected matching clump formats")
    sections = chunks(data)
    index = next(i for i, chunk in enumerate(sections) if chunk[0] == 26)
    geometry = chunks(sections[index][2])
    edited = next(c for c in chunks(edited_data) if c[0] == 26)
    _, panel = chunks(edited[2])
    old = geometry[25]
    if old[0] != 15 or struct.unpack_from("<I", old[2], 16)[0] != 24992:
        raise ValueError("Original Engine 11 interior did not match")
    if panel[0] != 15 or b"lsfd_mdt_screen" not in panel[2]:
        raise ValueError("Screen material missing from the replacement")
    geometry[25] = panel
    sections[index] = (26, sections[index][1], join(geometry))
    return pack(kind, version, join(sections))


def compose_txd(original, terminal):
    (kind, version, data), = chunks(original)
    (terminal_kind, _, terminal_data), = chunks(terminal)
    if kind != 22 or terminal_kind != 22:
        raise ValueError("Expected texture dictionaries")
    sections = chunks(data)
    names = {b"cad_body": b"lsfd_mdt_body", b"cad_screen": b"lsfd_mdt_screen"}
    additions = []
    for texture_kind, _, native in chunks(terminal_data):
        if texture_kind != 21:
            continue
        native_sections = chunks(native)
        header_kind, header_version, header = native_sections[0]
        name = header[8:40].split(b"\0", 1)[0]
        if name in names:
            new_name = names.pop(name)
            if new_name in data:
                raise ValueError("Texture name collision")
            native_sections[0] = (header_kind, header_version,
                                  header[:8] + new_name.ljust(32, b"\0") + header[40:])
            additions.append((21, version, join(native_sections)))
    if names:
        raise ValueError("Missing terminal texture")
    info_kind, info_version, info = sections[0]
    count, platform = struct.unpack("<HH", info)
    sections[0] = (info_kind, info_version, struct.pack("<HH", count + len(additions), platform))
    sections[1 + count:1 + count] = additions
    return pack(kind, version, join(sections))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("replacement", type=Path)
    parser.add_argument("terminal_txd", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    dff = compose_dff((args.original / "firetruk.dff").read_bytes(), args.replacement.read_bytes())
    txd = compose_txd((args.original / "firetruk.txd").read_bytes(), args.terminal_txd.read_bytes())
    (args.output / "firetruk.dff").write_bytes(dff)
    (args.output / "firetruk.txd").write_bytes(txd)


if __name__ == "__main__":
    main()
