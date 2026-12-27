"""Independently re-read the staged DFF with DragonFF and compare the source."""
import json
from pathlib import Path
from math import isclose
import sys

dragon_parent, original, staged, source_config, config = map(Path, sys.argv[1:])
sys.path.insert(0, str(dragon_parent / "dragonff"))
from gtaLib import dff


def read(file):
    model = dff.dff()
    model.load_file(str(file))
    return model


original_model, staged_model = read(original), read(staged)
base, = original_model.clumps
result, = staged_model.clumps
assert original_model.rw_version == staged_model.rw_version
assert [c.data for c in base.collisions] == [c.data for c in result.collisions]
assert len(result.frame_list) == len(base.frame_list) + 6
assert len(result.atomic_list) == len(base.atomic_list) + 1
assert len(result.geometry_list) == len(base.geometry_list) + 1
for old, new in zip(base.frame_list, result.frame_list):
    assert old.header_to_mem() == new.header_to_mem()
    assert old.name == new.name
for old, new in zip(base.atomic_list, result.atomic_list):
    assert (old.frame, old.geometry, old.flags) == (new.frame, new.geometry, new.flags)
for old, new in zip(base.geometry_list, result.geometry_list):
    assert old.vertices == new.vertices and old.normals == new.normals
    assert old.triangles == new.triangles and old.uv_layers == new.uv_layers

fixture = result.frame_list[-6]
assert fixture.name == "cab_led_fixtures"
assert result.frame_list[fixture.parent].name == "chassis_dummy"
assert result.atomic_list[-1].frame == len(base.frame_list)
assert result.atomic_list[-1].geometry == len(base.geometry_list)
names = set()
for frame in result.frame_list[-5:]:
    assert frame.parent == len(base.frame_list)
    assert isclose(frame.rotation_matrix.up.z, -1, abs_tol=1e-6)
    assert abs(frame.position.x) < .75 and 1.7 < frame.position.y < 3.5
    assert 1.48 < frame.position.z < 1.52
    names.add(frame.name)

lamps = result.geometry_list[-1]
assert len(lamps.triangles) == 510
assert lamps.normals and len(lamps.normals) == len(lamps.vertices)
assert len(lamps.uv_layers) == 1 and len(lamps.uv_layers[0]) == len(lamps.vertices)
assert all(0 <= u <= 1 and 0 <= v <= 1 for u, v in lamps.uv_layers[0])
assert {texture.name: tuple(material.color)
        for material in lamps.materials for texture in material.textures} == {
    "cab_led_white": (0, 16, 255, 255),
    "cab_led_red": (255, 8, 128, 255),
}

before = json.loads(source_config.read_text(encoding="utf-8-sig"))
after = json.loads(config.read_text(encoding="utf-8-sig"))
for name in names:
    assert after["lights"].pop(name)["corona"]["size"] == 0
if "lights" not in before:
    assert not after.pop("lights")
assert before == after
print(f"DragonFF verified {len(base.frame_list)} original frames, "
      f"{len(base.atomic_list)} original atomics, five new dummies and 510 lamp triangles.")
