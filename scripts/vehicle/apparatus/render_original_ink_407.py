"""Render only the original ink areas into transparent patches for installed 407 sprites.

Blender: -b firetruck-407.blend --python render_original_ink_407.py -- <Blender407> <patches>
Use the existing scene and packed TXD images. The companion apply step preserves
all pixels outside the patches, including the original silhouette alpha.
"""
import argparse
import json
import re
import sys
from pathlib import Path

import bpy
import numpy as np

parser = argparse.ArgumentParser()
parser.add_argument("assets", type=Path)
parser.add_argument("patches", type=Path)
parser.add_argument("--static-atlases", type=Path,
                    help="Render fixed print from the original extracted cad_gauges and cad_panels PNGs")
args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
args.patches.mkdir(parents=True, exist_ok=True)
profile = json.loads((args.assets / "firetruck-407.json").read_text())
source = Path(__file__).resolve().parents[3] / "client/apparatus"
definitions = (source / "label_readability_407.h").read_text()
excluded = definitions.split("staticInkExclusions[][2] = {",1)[1].split("};",1)[0]
excluded = {tuple(map(int,pair)) for pair in re.findall(r"\{(\d+),(\d+)\}",excluded)}
definitions = definitions.split("inline constexpr Legend legends[] = {", 1)[1].split("};", 1)[0]
rectangles = []
for match in re.finditer(r"\{(\d+),(\d+),(\d+),(\d+),([^\n]+)\}", definitions):
    left, top, right, bottom = map(int, match.groups()[:4])
    # The source dial titles intersect the needle printed on the TXD. Retain
    # the existing clean dynamic titles and the separately animated needle.
    if left < 800:
        rectangles.append((left, top, right, bottom, match[5].endswith(",true")))

scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 16
scene.cycles.use_denoising = False
scene.cycles.use_adaptive_sampling = False
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.resolution_percentage = 100
scene.render.use_border = True
scene.render.use_crop_to_border = True
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "None"
scene.view_settings.exposure = 0
scene.view_settings.gamma = 1
objects = [obj for obj in scene.objects if obj.type == "MESH"]
for obj in scene.objects:
    if obj.type == "LIGHT":
        obj.hide_render = True

def make_mask(name, size):
    image = bpy.data.images.new(name, size, size, alpha=True, float_buffer=True)
    image.colorspace_settings.name = "Non-Color"
    return image

mask = make_mask("Ink regions",1024)

def set_mask(static):
    pixels = np.zeros((1024,1024,4),dtype=np.float32)
    pixels[:,:,3] = 1
    for l,t,r,b,on_static in rectangles:
        if not static or on_static:
            pixels[1024-b:1024-t,l:r,:3] = 1
    mask.pixels.foreach_set(pixels.ravel())
    mask.update()

static_atlases = {}
if args.static_atlases:
    projection = (source/"label_projection_407.inc").read_text()
    for index,name in enumerate(("cad_gauges","cad_panels")):
        image = bpy.data.images.load(str((args.static_atlases/(name+".png")).resolve()))
        size = image.size[0]
        rgb = np.empty(size*size*4,dtype=np.float32)
        image.pixels.foreach_get(rgb)
        rgb = rgb.reshape(size,size,4)
        stencil = np.zeros_like(rgb)
        stencil[:,:,3] = 1
        region = projection.split(f"InkRegion regions{index}[] = {{",1)[1].split("};",1)[0]
        for coords in re.findall(r"\{([0-9.f,]+)\}",region):
            l,t,r,b,mode = [int(float(value.rstrip("f"))) for value in coords.split(",")]
            if mode == 3 or (index == 0 and (l,t) in excluded):
                continue
            window = rgb[size-b:size-t,l:r]
            low,high = window[:,:,:3].min(axis=2),window[:,:,:3].max(axis=2)
            if index == 0 and (l,t) == (268,780):
                ink = high < .83  # Black WARNING title on red.
            elif index == 0 and (l,t) == (138,770):
                ink = low > .06  # The source prints this plate in dim gray on black.
            elif mode == 2:
                ink = low > .34
            elif mode == 0:
                ink = low < .80
            elif mode == 4:
                ink = high < .40
            else:
                ink = high < .95
            pixels = stencil[size-b:size-t,l:r,:3]
            np.maximum(pixels,ink[:,:,None],out=pixels)
        image_mask = make_mask(name+" mask",size)
        image_mask.pixels.foreach_set(stencil.ravel())
        image_mask.update()
        static_atlases[name] = image,image_mask

for material in bpy.data.materials:
    if not material.use_nodes:
        material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    output = next((node for node in nodes if node.type == "OUTPUT_MATERIAL"),None)
    if output is None:
        output = nodes.new("ShaderNodeOutputMaterial")
    holdout = nodes.new("ShaderNodeHoldout")
    name = material.name.split(".",1)[0]
    texture = next((node for node in nodes if node.type == "TEX_IMAGE" and node.image and
                    f"/{name}/" in node.image.name),None)
    if texture is None or (name not in static_atlases if args.static_atlases else name != "cad_gauges"):
        links.new(holdout.outputs[0],output.inputs["Surface"])
        continue
    emission = nodes.new("ShaderNodeEmission")
    links.new(texture.outputs["Color"],emission.inputs["Color"])
    stencil = nodes.new("ShaderNodeTexImage")
    stencil.image = mask
    if args.static_atlases:
        texture.image,stencil.image = static_atlases[name]
    stencil.interpolation = "Closest"
    stencil.extension = "CLIP"
    for link in texture.inputs["Vector"].links:
        links.new(link.from_socket,stencil.inputs["Vector"])
    opacity = nodes.new("ShaderNodeMath")
    opacity.operation = "MULTIPLY"
    links.new(stencil.outputs["Color"],opacity.inputs[0])
    links.new(texture.outputs["Alpha"],opacity.inputs[1])
    mix = nodes.new("ShaderNodeMixShader")
    links.new(opacity.outputs[0],mix.inputs[0])
    links.new(holdout.outputs[0],mix.inputs[1])
    links.new(emission.outputs[0],mix.inputs[2])
    links.new(mix.outputs[0],output.inputs["Surface"])

def render(filename, bounds, names, pose):
    for obj in objects:
        obj.hide_render = obj.name not in names
    scene.frame_set(pose)
    x,y,r,b = bounds
    scene.render.border_min_x = (x+.001)/width
    scene.render.border_max_x = min(1,(r+.001)/width)
    scene.render.border_min_y = (height-b+.001)/height
    scene.render.border_max_y = min(1,(height-y+.001)/height)
    scene.render.filepath = str((args.patches / filename).resolve())
    bpy.ops.render.render(write_still=True)

for side, data in profile.items():
    width,height = data["size"]
    scene.camera = bpy.data.objects["Pump "+side]
    scene.render.resolution_x,scene.render.resolution_y = 2*width,2*height
    if args.static_atlases or side == "left":
        static = {"chassis","pump_panel","pump_"+side,"pump_ind_25","pump_ind_26"}
        static.update(obj.name for obj in objects if obj.name.startswith("dial_mask_"))
        set_mask(static=True)
        for tile in data["tiles"]:
            render(tile["file"],tile["bounds"],static,1)
    if args.static_atlases:
        continue
    set_mask(static=False)
    for layer in data["layers"]:
        name = layer["name"]
        if not name.startswith(("pump_knob_","pump_pull_")):
            continue
        for pose, (filename,bounds) in enumerate(zip(layer["frames"],layer["frameRects"]),1):
            render(filename,bounds,{name,name+"_hardware"},pose)
