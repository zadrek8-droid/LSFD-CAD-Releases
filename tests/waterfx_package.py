"""Check an extracted public LSFD CAD installation without starting GTA."""
import argparse
import hashlib
import json
import re
import struct
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    with path.open("rb") as file:
        return hashlib.file_digest(file, "sha256").hexdigest()


def check_directory(installation, expected_asi=None, commit=None):
    dirs = [p for p in installation.rglob("*") if p.is_dir() and p.name.lower() == "lsfd_cad"]
    assert len(dirs) == 1, "Expected one LSFD_CAD directory in the extract"
    data, = dirs
    asi = data.parent / "LSFD_CAD.asi"
    assert asi.is_file()
    asi_bytes = asi.read_bytes()
    pe, = struct.unpack_from("<I", asi_bytes, 60)
    assert asi_bytes[:2] == b"MZ" and asi_bytes[pe:pe + 6] == b"PE\0\0\x4c\x01", "ASI must be PE i386"
    stamp = re.search(rb"LSFD CAD V[0-9.]+ commit ([0-9a-f]{40})", asi_bytes)
    assert stamp and int(stamp[1], 16), "Missing or zero Git identity"
    if commit:
        assert stamp[1].decode() == commit
    if expected_asi:
        assert digest(asi) == digest(expected_asi)
    assert not re.search(rb"(?i)[df]:[\\/](?:Modding GTA SA|Users[\\/]|Resources[\\/]|LSFD)", asi_bytes)

    water = data / "Resources" / "WaterFX"
    approved = {}
    for row in (ROOT / "scripts/waterfx.sha256").read_text().splitlines():
        checksum, name = row.split("  ")
        approved[name] = checksum
    approved.update({
        "lsfd_hose_ribbed.dff": "2cd3ad3b3cc51b254810801c86c287a229b1a20430e525a8c5e92a0b6d155f21",
        "lsfd_hose_ribbed.txd": "95bc998b3053a6a176628e580335a54ae1454a8faf3d993ed331b96bfee77589",
        "water-flow.wav": "16210a5b7edacee77ae13684e5d5a8ea113e80703bf5464f95815d34d264799f",
        "waterfx-transform.defaults.json": digest(ROOT / "client/resources/waterfx-transform.defaults.json"),
    })
    assert {p.name for p in water.iterdir()} == approved.keys()
    for name, checksum in approved.items():
        path = water / name
        assert not path.is_symlink() and digest(path) == checksum, name
        if path.suffix == ".dds":
            raw = path.read_bytes()
            head = struct.unpack_from("<32I", raw)
            width, height, levels = head[4], head[3], head[7]
            assert (head[0], head[1], head[22], head[23], head[26]) == (
                0x20534444, 124, 32, 0xff0000, 0xff000000), name
            assert width == height and (
                (width == 1024 and 4 <= levels <= 11) or (width == 2048 and 4 <= levels <= 8)
            ), name
            assert len(raw) == 128 + sum((width >> n) ** 2 * 4 for n in range(levels)), name
        elif path.suffix == ".json":
            json.loads(path.read_bytes())
        elif path.suffix in (".dff", ".txd"):
            raw = path.read_bytes()
            kind, size, _ = struct.unpack_from("<III", raw)
            assert kind == (0x10 if path.suffix == ".dff" else 0x16) and size + 12 == len(raw), name
    with wave.open(str(water / "water-flow.wav"), "rb") as sound:
        assert sound.getnchannels() in (1, 2) and sound.getnframes() > 0
    assert (data / "lib" / "lsfd_bass.dll").is_file()
    assert not (data / "config.ini").exists()
    print(f"WaterFX: {len(approved)} approved resources, one data root, x86 ASI {digest(asi)}, commit {stamp[1].decode()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installation", type=Path)
    parser.add_argument("--expected-asi", type=Path)
    parser.add_argument("--commit")
    args = parser.parse_args()
    check_directory(args.installation, args.expected_asi, args.commit)
