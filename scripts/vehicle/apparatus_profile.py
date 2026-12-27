"""Run in Blender after DragonFF import. Local axes remain uncalibrated until round trip."""
import hashlib
import json
from pathlib import Path


def export(objects, name, output):
    frames = {}
    for obj in objects:
        matrix = obj.matrix_local
        frame = obj.get("lsfd_frame", obj.name)
        if not frame or frame in frames:
            raise ValueError(frame)
        frames[frame] = dict(
            name=obj.name, parent=obj.parent.get("lsfd_frame", obj.parent.name) if obj.parent else None,
            local=[list(row) for row in matrix], pivot=list(matrix.translation),
            rotation=list(matrix.to_quaternion()), dimensions=list(obj.dimensions),
            bounds=[list(v) for v in obj.bound_box] if obj.type == "MESH" else None,
            materials=[slot.name for slot in obj.material_slots],
            role=obj.get("lsfd_role"), control=obj.get("lsfd_control"),
            axis=list(obj.get("lsfd_axis", [])), limits=list(obj.get("lsfd_limits", [])),
            anchors=list(obj.get("lsfd_anchors", [])))
    data = dict(schema=1, model=name, space="Blender-local", calibrated=False, frames=frames)
    data["signature"] = hashlib.sha256(json.dumps(data, sort_keys=True, allow_nan=False).encode()).hexdigest()
    Path(output).write_text(json.dumps(data, indent=2, allow_nan=False), encoding="utf8")
