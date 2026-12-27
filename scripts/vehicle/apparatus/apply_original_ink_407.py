"""Apply transparent Blender ink patches without changing the sprite alpha or other pixels."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image

parser = argparse.ArgumentParser()
parser.add_argument("assets", type=Path)
parser.add_argument("patches", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--static-text", action="store_true")
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
profile = json.loads((args.assets / "firetruck-407.json").read_text())

for data in profile.values():
    filenames = [tile["file"] for tile in data["tiles"]]
    filenames.extend(name for layer in data["layers"] for name in layer.get("frames",[]))
    baked = []
    for name in filenames:
        patch = args.patches / name
        if not patch.is_file():
            continue
        with Image.open(patch) as render, Image.open(args.assets / name) as sprite:
            rgb = np.array(sprite.convert("RGBA"))
            ink = np.array(render.convert("RGBA"))
        if rgb.shape != ink.shape:
            raise ValueError(f"Blender crop differs from the installed sprite: {name}")
        # Retain the shaded paper wherever the source has no ink. Only the
        # contrast-bearing pixels from the direct texture replace the render.
        area = (ink[:,:,3] > 0) & (rgb[:,:,3] > 0)
        if not args.static_text:
            area &= ink[:,:,:3].min(axis=2) < 246
        if not area.any():
            continue
        coverage = ink[area,3:4].astype(np.uint16)
        original = rgb[area,:3].astype(np.uint16)
        source = ink[area,:3].astype(np.uint16)
        rgb[area,:3] = (source*coverage+original*(255-coverage)+127)//255
        Image.fromarray(rgb).save(args.output/name)
        baked.append(name)
    data["staticInk" if args.static_text else "originalInk"] = baked

(args.output/"firetruck-407.json").write_text(json.dumps(profile,indent=2)+"\n")
