#!/usr/bin/env python3
"""Read-only inventory of text IPL enex records from a locally owned GTA SA installation."""
import argparse
import csv
import json
import math
from pathlib import Path


def scan(root):
    records, errors, skipped = [], [], []
    for path in sorted(root.rglob("*")):
        if not path.is_file() or path.suffix.lower() != ".ipl":
            continue
        rel = path.relative_to(root).as_posix()
        try:
            raw = path.read_bytes()
        except OSError as exc:
            errors.append({"file": rel, "error": str(exc)})
            continue
        if raw[:4].lower() == b"bnry" or b"\x00" in raw:
            skipped.append(rel)
            continue
        section = False
        for line_no, raw_line in enumerate(raw.decode("cp1252", errors="replace").splitlines(), 1):
            line = raw_line.split("#", 1)[0].strip()
            if not line:
                continue
            if line.lower() == "enex":
                section = True
                continue
            if line.lower() == "end":
                section = False
                continue
            if not section:
                continue
            try:
                fields = next(csv.reader([line], skipinitialspace=True))
                if len(fields) != 18:
                    raise ValueError(f"expected 18 fields, got {len(fields)}")
                numeric = [float(x) for x in fields[:11]]
                if not all(math.isfinite(x) for x in numeric):
                    raise ValueError("nonfinite coordinate or extent")
                if any(x < 0 for x in numeric[4:7]):
                    raise ValueError("negative entrance extent")
                area, flags = int(fields[11]), int(fields[12], 0) if fields[12].lower().startswith("0x") else int(fields[12])
                sky, peds, start, end = [int(x) for x in fields[14:]]
                if not 0 <= area <= 255 or not 0 <= flags <= 65535:
                    raise ValueError("area or flags out of bounds")
                if not 0 <= start <= 24 or not 0 <= end <= 24:
                    raise ValueError("invalid opening hour")
                records.append({
                    "file": rel, "line": line_no, "name": fields[13].strip(),
                    "entrance": numeric[:3], "entrance_angle": numeric[3],
                    "extent": numeric[4:7], "exit": numeric[7:10],
                    "exit_angle": numeric[10], "target_area": area,
                    "flags": flags, "sky": sky, "ped_count": peds,
                    "time_on": start, "time_off": end,
                })
            except (ValueError, csv.Error, IndexError) as exc:
                errors.append({"file": rel, "line": line_no, "error": str(exc)})
    # Coordinate/name grouping is only a duplicate candidate signal; never claim unique buildings.
    groups = {}
    for record in records:
        key = (record["name"], *[round(x, 2) for x in record["entrance"]],
               *[round(x, 2) for x in record["exit"]], record["target_area"])
        groups.setdefault(key, []).append(record)
    return {
        "scope": "text IPL files, including unmounted files; binary and IMG contents excluded",
        "native_pool_capacity": 400,
        "portal_records": len(records),
        "coordinate_name_groups": len(groups),
        "duplicate_candidates": [g for g in groups.values() if len(g) > 1],
        "records": records, "skipped_binary": skipped, "parse_errors": errors,
        "unique_walkable_buildings": None,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_root", type=Path)
    parser.add_argument("--out", type=Path, required=True, help="new report file, never overwrites")
    args = parser.parse_args()
    root = args.game_root.resolve()
    if not root.is_dir():
        parser.error("game_root must be a directory")
    out = args.out.resolve()
    if root == out or root in out.parents:
        parser.error("write the report outside the game installation")
    result = scan(root)
    with out.open("x", encoding="utf-8") as handle:
        json.dump(result, handle, indent=2, ensure_ascii=False)
        handle.write("\n")
    print(f"{result['portal_records']} portal records; {len(result['parse_errors'])} parse errors")
    print("This is not a count of walkable buildings. No game files changed.")


if __name__ == "__main__":
    main()
