#!/usr/bin/env python3
"""Stage user-supplied GTA SA classic replacements, without changing game files."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import sys
from collections import Counter

CATALOG = Path(__file__).with_name("modern_vehicles.json")
STEM = re.compile(r"[A-Za-z0-9_]{1,19}\Z")
MAX_BYTES = 16 * 1024 * 1024

def read_vehicle_ide(path):
    rows = {}
    in_cars = False
    for raw in path.read_text(encoding="latin-1").splitlines():
        line = raw.split("#", 1)[0].strip()
        if line.lower() == "cars":
            in_cars = True
            continue
        if line.lower() == "end":
            in_cars = False
            continue
        if not in_cars or not line:
            continue
        fields = [v.strip().lower() for v in line.split(",")]
        if len(fields) < 4:
            raise ValueError("Malformed vehicles.ide line: " + line)
        model_id = int(fields[0])
        if model_id in rows:
            raise ValueError("Duplicate model ID: " + str(model_id))
        rows[model_id] = tuple(fields[1:4])
    if not rows:
        raise ValueError("No cars section in vehicles.ide")
    return rows

def check_asset(path, chunk_type):
    if path.is_symlink() or not path.is_file():
        raise ValueError("Missing or unsafe asset: " + str(path))
    size = path.stat().st_size
    if not 12 < size <= MAX_BYTES:
        raise ValueError("Asset size outside supported range: " + str(path))
    with path.open("rb") as f:
        kind, payload, _version = struct.unpack("<III", f.read(12))
        if kind != chunk_type or not 0 < payload <= size - 12:
            raise ValueError("Unexpected RenderWare header: " + str(path))
        f.seek(0)
        return hashlib.sha256(f.read()).hexdigest()

def plan(ide, assets, catalog, allow_experimental=False):
    rows = read_vehicle_ide(ide)
    textures = Counter(row[1] for row in rows.values())
    models = Counter(row[0] for row in rows.values())
    allowed = {x["id"]: x for x in catalog["vehicles"]}
    if not assets.is_dir() or assets.is_symlink():
        raise ValueError("Assets must be a local directory")
    result, targets = [], set()
    for folder in sorted(assets.iterdir()):
        if not folder.is_dir():
            continue
        if folder.is_symlink() or not folder.name.isascii() or not folder.name.isdecimal():
            raise ValueError("Expected real numeric model-ID folder: " + str(folder))
        model_id = int(folder.name)
        if str(model_id) != folder.name or model_id not in allowed or model_id not in rows:
            raise ValueError("Unknown or unsupported model ID: " + folder.name)
        model, txd, kind = rows[model_id]
        spec = allowed[model_id]
        if spec.get("stageMode", "standard") != "standard" and not allow_experimental:
            raise ValueError("Experimental slot requires explicit review and opt-in: " + folder.name)
        if kind != spec.get("nativeType", kind) or kind not in {"car", "bike", "boat", "plane", "heli", "quad", "bmx", "mtruck"} or not STEM.fullmatch(model) or not STEM.fullmatch(txd):
            raise ValueError("Unsupported vehicle slot: " + folder.name)
        if textures[txd] != 1 or models[model] != 1:
            raise ValueError("Shared model/texture dictionary: " + folder.name)
        files = []
        for name, chunk in [(model + ".dff", 0x10), (txd + ".txd", 0x16)]:
            if name in targets:
                raise ValueError("Duplicate archive target: " + name)
            source = folder / name
            digest = check_asset(source, chunk)
            targets.add(name)
            files.append((source, name, digest))
        # Never silently ignore additional tuning parts or handling files.
        extras = [p.name for p in folder.iterdir()
                  if p.suffix.lower() in {".dff", ".txd", ".ide", ".dat", ".col"}
                  and p.name not in {f[1] for f in files}]
        if extras:
            raise ValueError("Additional game assets need manual integration: " + str(extras))
        result.append((allowed[model_id], files))
    if not result:
        raise ValueError("No complete replacement pairs supplied")
    return result

def stage(entries, output):
    # Exclusive directory creation; never replace any existing game files.
    output.mkdir()
    try:
        report = []
        for vehicle, files in entries:
            record = dict(vehicle, files=[])
            for src, name, digest in files:
                dest = output / name
                with src.open("rb") as inp, dest.open("xb") as out:
                    shutil.copyfileobj(inp, out)
                if hashlib.sha256(dest.read_bytes()).hexdigest() != digest:
                    raise ValueError("Asset changed during staging: " + name)
                record["files"].append({"name": name, "sha256": digest})
            report.append(record)
        (output / "living_world_vehicle_report.json").write_text(
            json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    except Exception:
        shutil.rmtree(output)
        raise

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vehicles-ide", type=Path, required=True)
    parser.add_argument("--assets", type=Path, required=True)
    parser.add_argument("--allow-experimental", action="store_true", help="Opt in only after slot-specific compatibility review")
    parser.add_argument("--output", type=Path, help="New staging directory; omit for dry run")
    args = parser.parse_args()
    try:
        entries = plan(args.vehicles_ide, args.assets,
                       json.loads(CATALOG.read_text(encoding="utf-8")), args.allow_experimental)
        for vehicle, files in entries:
            print(f"{vehicle['id']}: {vehicle['name']} -> " + ", ".join(f[1] for f in files))
        if args.output:
            stage(entries, args.output)
        print(f"{len(entries)} validated pairs; game files unchanged.")
    except (OSError, ValueError, KeyError, struct.error) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
