"""Validate the checked-in source pack without Blender or GTA."""
import base64
import json
import math
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PACK = ROOT / "assets/living_world/interactive_props/props.gltf"
HEADER = ROOT / "source/extensions/LivingWorld/BuildingObjectVisuals.h"

def check():
    g = json.loads(PACK.read_text(encoding="utf-8"))
    assert g["asset"]["version"] == "2.0"
    assert len(g["buffers"]) == 1
    buffer = g["buffers"][0]
    prefix, encoded = buffer["uri"].split(",", 1)
    assert prefix == "data:application/octet-stream;base64"
    raw = base64.b64decode(encoded, validate=True)
    assert len(raw) == buffer["byteLength"]
    objects = g["extras"]["objects"]
    names = {m["name"] for m in g["meshes"]}
    assert len(names) == len(g["meshes"]) == 49
    assert names == set(objects)
    assert len(g["extras"]["stateMap"]) == 7
    for states in g["extras"]["stateMap"].values():
        assert set(states.values()) <= names
    source_names = set(re.findall(r'"([a-z]+(?:_[a-z]+)*)"', HEADER.read_text(encoding="utf-8")))
    assert source_names <= names
    def vectors(index):
        a = g["accessors"][index]
        view = g["bufferViews"][a["bufferView"]]
        start, length = view["byteOffset"], view["byteLength"]
        assert view["buffer"] == 0 and start % 4 == 0
        assert a["type"] == "VEC3" and a["componentType"] == 5126
        assert length == 12 * a["count"] and start + length <= len(raw)
        values = list(struct.iter_unpack("<fff", raw[start:start+length]))
        assert all(math.isfinite(x) for v in values for x in v)
        return a, values
    triangles = 0
    for i, mesh in enumerate(g["meshes"]):
        assert objects[mesh["name"]]["mesh"] == i
        assert mesh["primitives"]
        for p in mesh["primitives"]:
            a, positions = vectors(p["attributes"]["POSITION"])
            _, normals = vectors(p["attributes"]["NORMAL"])
            assert len(positions) == len(normals) and len(positions) % 3 == 0
            assert 0 <= p["material"] < len(g["materials"])
            for k in range(3):
                assert math.isclose(min(v[k] for v in positions), a["min"][k], abs_tol=1e-6)
                assert math.isclose(max(v[k] for v in positions), a["max"][k], abs_tol=1e-6)
            for v in normals:
                assert math.isclose(sum(x*x for x in v), 1.0, abs_tol=1e-5)
            triangles += len(positions) // 3
    assert triangles == 4836
    print(f"OK: {len(names)} meshes, {triangles} triangles, seven state mappings")

if __name__ == "__main__":
    check()
