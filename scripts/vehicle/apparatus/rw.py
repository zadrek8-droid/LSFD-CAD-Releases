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
