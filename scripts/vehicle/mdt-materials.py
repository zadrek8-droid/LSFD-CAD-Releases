"""Update Engine 11 MDT materials, preserving every other RenderWare chunk."""
import argparse
import struct
from importlib import import_module
from pathlib import Path

rw = import_module("compose-engine11")


def rebuild(item, transform):
    kind, version, raw = item
    return kind, version, rw.join(transform(child) for child in rw.chunks(raw))


def tune(material):
    if material[0] != 7:
        return material
    name, ambient, diffuse = next(
        ((name, ambient, diffuse) for name, ambient, diffuse in [
            (b"lsfd_mdt_screen\0", 1.0, .30), (b"lsfd_mdt_body\0", .78, .53)
        ] if name in material[2]), (None, None, None)
    )
    if not name:
        return material
    def header(child):
        kind, version, raw = child
        if kind != 1:
            return child
        if len(raw) != 28:
            raise ValueError("Unexpected material structure")
        color = bytes((255, 255, 255, raw[7])) if name.startswith(b"lsfd_mdt_screen") else raw[4:8]
        return kind, version, raw[:4] + color + raw[8:16] + struct.pack("<fff", ambient, 0., diffuse)
    return rebuild(material, header)


def patch(source):
    (root,) = rw.chunks(source)
    count = 0
    def geometry(item):
        nonlocal count
        if item[0] != 15 or b"lsfd_mdt_screen\0" not in item[2]:
            return item
        count += 1
        return rebuild(item, lambda child: rebuild(child, tune) if child[0] == 8 else child)
    result = rebuild(root, lambda item: rebuild(item, geometry) if item[0] == 26 else item)
    if count != 1:
        raise ValueError("Expected one Engine 11 terminal geometry")
    return rw.pack(*result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = args.source.read_bytes()
    altered = patch(data)
    assert len(altered) == len(data)
    assert patch(altered) == altered
    args.output.write_bytes(altered)
