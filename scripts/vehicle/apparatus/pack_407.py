"""Pack the tiled Blender renders and create previews from shipping layers."""
import argparse
import json
import math
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont

parser = argparse.ArgumentParser()
parser.add_argument("render", type=Path)
parser.add_argument("resources", type=Path)
parser.add_argument("previews", type=Path)
parser.add_argument("fonts", type=Path)
args = parser.parse_args()
profile = json.loads((args.render / "profile.json").read_text())
args.resources.mkdir(parents=True, exist_ok=True)
args.previews.mkdir(parents=True, exist_ok=True)
sample = dict(engage=1, primer=.6, auxL=.42, tank=1, out30=.62, out83=.35,
              pressure=120, intake=17, psi30=110, psi83=95)
readouts = dict(rpm="1680", temperature="42", message="5 L/s", voltage="13.8", oil="48")

for side, data in profile.items():
    width, height = data["size"]
    base = Image.open(args.render / f"{side}.png").convert("RGBA")
    if base.size != (width*2, height*2):
        raise ValueError(f"Invalid base resolution for {side}: {base.size}")
    data["tiles"] = []
    for y in range(0, height, 800):
        for x in range(0, width, 800):
            bounds = [x, y, min(x+800, width), min(y+800, height)]
            filename = f"{side}-{x}-{y}.png"
            base.crop([v*2 for v in bounds]).save(args.resources / filename)
            data["tiles"].append(dict(bounds=bounds, file=filename))
    for layer in data["layers"]:
        names = layer.get("frames", [])
        if not names:
            continue
        x0, y0, x1, y1 = layer["crop"]
        value = sample.get(layer["key"], 0)
        if layer["kind"] == "indicator":
            number = int(layer["name"].rsplit("_", 1)[1])
            row = number - (56 if number >= 56 else 49)
            fraction = .15 if number >= 56 else .81
            value = int(fraction < .25 if row == 4 else fraction >= 1-.25*row)
        selected = round(max(0, min(1, value))*(len(names)-1))
        layer["frameRects"] = []
        for index, name in enumerate(names):
            image = Image.open(args.render / name).convert("RGBA")
            if (image.size != (2*(x1-x0), 2*(y1-y0)) or image.width > 2048 or
                    image.height > 2048 or image.getbbox() is None):
                raise ValueError(f"Invalid crop for {name}: {image.size}")
            if layer["kind"] == "gauge":
                # The original pointer plane samples a dark needle on white
                # dial paper. Keep the Blender-rendered ink as its alpha matte.
                ink = image.convert("L").point(lambda v: max(0, min(255, (170-v)*255//110)))
                image.putalpha(ImageChops.multiply(image.getchannel("A"), ink))
                if image.getbbox() is None:
                    raise ValueError(f"Missing gauge ink in {name}")
            if layer["kind"] == "gauge":
                rect = (0,0,image.width,image.height)
            else:
                left, top, right, bottom = image.getchannel("A").getbbox()
                rect = (max(0,left-2),max(0,top-2),
                        min(image.width,right+2),min(image.height,bottom+2))
            layer["frameRects"].append([x0+rect[0]/2,y0+rect[1]/2,
                                        x0+rect[2]/2,y0+rect[3]/2])
            image.crop(rect).save(args.resources / name)
            if index != selected:
                continue
            if layer["kind"] == "gauge":
                px, py = layer["pivot"]
                image = image.rotate(-math.degrees(4.712389*value/500),
                    center=(2*(px-x0), 2*(py-y0)), resample=Image.Resampling.BICUBIC)
            base.alpha_composite(image, (2*x0, 2*y0))
    draw = ImageDraw.Draw(base)
    for display in data["displays"]:
        key = display["key"]
        if key in readouts:
            draw.text(tuple(2*x for x in display["point"]), readouts[key], anchor="mm",
                      font=ImageFont.truetype(str(args.fonts / "Inter-SemiBold.ttf"), 27),
                      fill=(255, 130, 74))
    preview = Image.new("RGBA", (1600, 1000), (13, 17, 22, 255))
    base.thumbnail((1510, 940), Image.Resampling.LANCZOS)
    preview.alpha_composite(base, ((1600-base.width)//2, (1000-base.height)//2))
    preview.convert("RGB").save(args.previews / f"v1.0.4-{side}.png")
(args.resources / "firetruck-407.json").write_text(
    json.dumps(profile, indent=2) + "\n", encoding="utf-8")

physical = args.render / "physical-leds.png"
if physical.is_file():
    Image.open(physical).save(args.previews / "v1.0.4-physical-leds.png")
