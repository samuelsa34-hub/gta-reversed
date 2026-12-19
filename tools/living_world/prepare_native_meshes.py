"""Prepare standalone local-space meshes for the COL3 candidates.

Run in ordinary Python (no Blender required). No game files are modified.
The source objects are independent prototypes, not vehicle/ped models.
"""
import argparse
import base64
import json
import math
from pathlib import Path
import re
import shutil
import struct
from collections import defaultdict

ROOT = Path(__file__).resolve().parents[2] / "assets/living_world"
SAFE_NAME = re.compile(r"lw[0-9]{4}\Z")

def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))

def source_index(root):
    index = {}
    for folder in ("world_library", "world_library_extra"):
        directory = root / folder
        manifest = read_json(directory / "manifest.json")
        for cat in manifest["categories"].values():
            for model in cat["models"]:
                key = model["id"]
                if key in index:
                    raise ValueError("Duplicate source ID " + key)
                index[key] = (directory / cat["meshFile"], model)
    return index

def parse_gallery(path):
    verts, objects = [], {}
    obj = material = group = None
    for line in path.read_text(encoding="utf-8").splitlines():
        p = line.split()
        if not p or p[0].startswith("#"):
            continue
        if p[0] == "v":
            if len(p) != 4:
                raise ValueError("Expected three vertex coordinates")
            v = tuple(map(float, p[1:]))
            if not all(map(math.isfinite, v)):
                raise ValueError("Nonfinite coordinate")
            verts.append(v)
        elif p[0] == "o":
            obj = p[1]
            if obj in objects:
                raise ValueError("Duplicate gallery object")
            objects[obj] = []
            material = group = None
        elif p[0] == "g":
            group = p[1]
        elif p[0] == "usemtl":
            material = p[1]
        elif p[0] == "f":
            if obj is None or group is None or material is None or len(p) != 4:
                raise ValueError("Missing object/group/material or nontriangle face")
            indices = tuple(int(x) - 1 for x in p[1:])
            if min(indices) < 0 or max(indices) >= len(verts) or len(set(indices)) != 3:
                raise ValueError("Invalid vertex index")
            objects[obj].append((group, material, indices))
    return verts, objects

def local_obj(name, vertices, faces, offset):
    if not SAFE_NAME.fullmatch(name) or len(offset) != 3:
        raise ValueError("Invalid model name or offset")
    if not faces:
        raise ValueError("Empty mesh")
    used = sorted({idx for _, _, f in faces for idx in f})
    remap = {idx: i + 1 for i, idx in enumerate(used)}
    lines = ["mtllib world.mtl", "o " + name]
    for idx in used:
        p = [vertices[idx][k] - offset[k] for k in range(3)]
        lines.append("v " + " ".join(f"{x:.5f}" for x in p))
    prior = None
    for group, material, f in faces:
        if prior != (group, material):
            lines.extend(("g " + group, "usemtl " + material))
            prior = group, material
        lines.append("f " + " ".join(str(remap[i]) for i in f))
    return "\n".join(lines) + "\n"

def prepare(root, output):
    pack = read_json(root / "native_collision/col3_bundle.json")
    index = source_index(root)
    if len(index) != 345:
        raise ValueError("Unexpected source count")
    cached = {}
    output.mkdir(parents=False, exist_ok=False)
    try:
        shutil.copyfile(root / "world_library/world.mtl", output / "world.mtl")
        seen = set()
        for row in pack["manifest"]["models"]:
            name = row["name"]
            if not SAFE_NAME.fullmatch(name) or name in seen:
                raise ValueError("Unsafe or duplicate name")
            seen.add(name)
            source, model = index[row["source"]]
            if source not in cached:
                cached[source] = parse_gallery(source)
            verts, objects = cached[source]
            faces = objects[row["source"]]
            if len(faces) != model["triangles"]:
                raise ValueError("Manifest triangle mismatch")
            obj = local_obj(name, verts, faces, model["galleryOffset"])
            col = base64.b64decode(pack["files"][name + ".col"], validate=True)
            if col[:4] != b"COL3" or len(col) != row["bytes"] or struct.unpack_from("<I", col, 4)[0] != len(col)-8:
                raise ValueError("Invalid collision header")
            if col[8:14].decode("ascii") != name:
                raise ValueError("Collision name mismatch")
            (output / (name + ".obj")).write_text(obj, encoding="utf-8")
            (output / (name + ".col")).write_bytes(col)
        (output / "manifest.json").write_text(json.dumps(pack["manifest"], indent=2) + "\n", encoding="utf-8")
        return len(seen)
    except Exception:
        shutil.rmtree(output)
        raise

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    print(f"Prepared {prepare(ROOT, args.output)} local OBJ/COL pairs; no game files changed.")
