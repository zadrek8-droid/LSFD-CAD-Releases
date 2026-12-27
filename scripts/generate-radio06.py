"""Generate missing LSFD voice fragments using the local Kokoro installation."""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import subprocess
import tempfile

from kokoro import KPipeline
import numpy as np
import soundfile as sf
import torch

ROOT = Path(__file__).resolve().parents[1]


def generate():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bank", type=Path, default=ROOT / "Resources/Radio")
    parser.add_argument("--voice", action="append", choices=("am_onyx", "am_eric", "am_liam"),
                        help="Generate only this voice (repeatable).")
    parser.add_argument("--event", action="append", help="Generate only this event (repeatable).")
    args = parser.parse_args()
    bank = args.bank.resolve()
    catalog = json.loads((ROOT / "shared/radio/speech.json").read_text())
    torch.set_num_threads(min(os.cpu_count() or 1, 6))
    pipeline = None
    identifiers = {f"id_{key}": [name + ","] for key, name in catalog["identifiers"].items()}
    with tempfile.TemporaryDirectory(prefix="lsfd-voice-") as temp:
        wav = Path(temp) / "fragment.wav"
        for voice, category in (("am_onyx", "general"), ("am_eric", "tactical"), ("am_liam", "tactical")):
            if args.voice and voice not in args.voice:
                continue
            events = identifiers | catalog[category]
            if args.event:
                unknown = set(args.event) - events.keys()
                if unknown:
                    parser.error(f"{voice} has no speech for: {', '.join(sorted(unknown))}")
                events = {key: events[key] for key in args.event}
            directory = bank / "Voices" / voice / "Fragments"
            directory.mkdir(parents=True, exist_ok=True)
            for key, variants in events.items():
                for index, phrase in enumerate(variants, 1):
                    path = directory / f"{key}_{index:02}.mp3"
                    if path.is_file() and path.stat().st_size >= 128:
                        continue
                    if pipeline is None:
                        pipeline = KPipeline(lang_code="a", device="cpu")
                    chunks = [result.audio.numpy() for result in pipeline(phrase, voice=voice, speed=1.05)
                              if result.audio is not None]
                    sf.write(wav, np.concatenate(chunks), 24000)
                    pending = path.with_suffix(".tmp")
                    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(wav), "-af",
                                    "highpass=f=320,lowpass=f=3350,acompressor=threshold=0.09:ratio=3:makeup=1.5",
                                    "-ac", "1", "-ar", "24000", "-b:a", "48k", "-f", "mp3", str(pending)],
                                   check=True)
                    pending.replace(path)
                    print(path.relative_to(bank), flush=True)
    index = []
    for path in sorted((bank / "Voices").rglob("*.mp3")):
        if path.stat().st_size < 128:
            continue
        relative = path.relative_to(bank)
        _, voice, kind, folder, *_ = relative.parts
        event, variant = re.fullmatch(r"(.+?)(?:_(\d+))?", path.stem).groups()
        speaker = {
            "Metro": "METRO",
            "Units": folder,
            "Fragments": event[3:] if event.startswith("id_") else "*",
        }.get(kind, "*")
        index.append(dict(
            voice=voice, speaker=speaker,
            recipient=folder if kind == "Metro" and folder != "General" else "",
            event=event, variant=int(variant or 1), kind=kind, file=relative.as_posix(),
            bytes=path.stat().st_size, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
        ))
    (bank / "index.json").write_text(json.dumps(index, indent=2) + "\n")
    clips = [row["file"] for row in index]
    (bank / "voice_manifest.json").write_text(json.dumps({"files": clips}, indent=2) + "\n")



if __name__ == "__main__":
    generate()
