#!/usr/bin/env python3
"""Build a separate GTA SA PC VER2 IMG with validated vehicle replacements."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
from stage_modern_vehicles import CATALOG, plan

SECTOR = 2048
HEADER = struct.Struct("<4sI")
ENTRY = struct.Struct("<IHH24s")
MAX_ARCHIVE = 0x7fffffff

def sectors(n):
    return (n + SECTOR - 1) // SECTOR

def read_directory(stream):
    stream.seek(0, 2)
    length = stream.tell()
    stream.seek(0)
    magic, count = HEADER.unpack(stream.read(HEADER.size))
    if magic != b"VER2" or not 0 < count <= 100000:
        raise ValueError("Not a supported GTA SA VER2 archive")
    first = sectors(HEADER.size + count * ENTRY.size)
    if first * SECTOR > length or length > MAX_ARCHIVE:
        raise ValueError("Invalid archive length")
    entries, seen, intervals = [], set(), []
    for _ in range(count):
        offset, size, stored, raw = ENTRY.unpack(stream.read(ENTRY.size))
        name = raw.split(b"\0", 1)[0].decode("ascii").lower()
        blocks = stored or size
        if not name or name in seen or not blocks or offset < first:
            raise ValueError("Invalid or duplicate archive entry: " + name)
        if size and stored and size != stored:
            raise ValueError("Compressed/differently sized entries unsupported: " + name)
        if (offset + blocks) * SECTOR > length:
            raise ValueError("Truncated entry: " + name)
        seen.add(name)
        intervals.append((offset, offset + blocks))
        entries.append((name, offset, blocks, raw))
    intervals.sort()
    if any(a[1] > b[0] for a, b in zip(intervals, intervals[1:])):
        raise ValueError("Overlapping archive entries")
    return entries

def rebuild(source, replacements, output):
    if not replacements:
        raise ValueError("No replacement data")
    if source.resolve() == output.resolve():
        raise ValueError("Original archive must remain unchanged")
    with source.open("rb") as src:
        entries = read_directory(src)
        missing = set(replacements) - {e[0] for e in entries}
        if missing:
            raise ValueError("Missing original entries: " + ", ".join(sorted(missing)))
        # Preserve directory order and pack all files contiguously, as required
        # by native streaming. Never insert extra model IDs or rename entries.
        offset = sectors(HEADER.size + len(entries) * ENTRY.size)
        directory = []
        for name, old_offset, old_blocks, raw in entries:
            blocks = sectors(len(replacements[name])) if name in replacements else old_blocks
            if not 0 < blocks <= 65535:
                raise ValueError("Entry exceeds sector limits: " + name)
            directory.append((offset, blocks, 0, raw))
            offset += blocks
        if offset * SECTOR > MAX_ARCHIVE:
            raise ValueError("Result exceeds conservative 2 GiB limit")
        created = False
        try:
            with output.open("xb") as dst:
                created = True
                dst.write(HEADER.pack(b"VER2", len(entries)))
                for item in directory:
                    dst.write(ENTRY.pack(*item))
                dst.write(bytes(directory[0][0] * SECTOR - dst.tell()))
                for (name, old_offset, old_blocks, _), (_, blocks, _, _) in zip(entries, directory):
                    if name in replacements:
                        payload = replacements[name]
                        dst.write(payload)
                        dst.write(bytes(blocks * SECTOR - len(payload)))
                    else:
                        src.seek(old_offset * SECTOR)
                        remaining = old_blocks * SECTOR
                        while remaining:
                            chunk = src.read(min(remaining, 1024 * 1024))
                            if not chunk:
                                raise ValueError("Original archive changed or truncated")
                            dst.write(chunk)
                            remaining -= len(chunk)
            with output.open("rb") as dst:
                actual = read_directory(dst)
                if len(actual) != len(entries):
                    raise ValueError("Verification failed: count")
                for (name, off, blocks, _), expected in zip(actual, directory):
                    if (off, blocks) != expected[:2]:
                        raise ValueError("Verification failed: directory")
                    if name in replacements:
                        dst.seek(off * SECTOR)
                        if dst.read(len(replacements[name])) != replacements[name]:
                            raise ValueError("Verification failed: payload")
        except Exception:
            if created:
                output.unlink()
            raise

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vehicles-ide", type=Path, required=True)
    parser.add_argument("--assets", type=Path, required=True)
    parser.add_argument("--allow-experimental", action="store_true", help="Opt in only after slot-specific compatibility review")
    parser.add_argument("--source-img", type=Path, required=True)
    parser.add_argument("--output-img", type=Path, required=True)
    args = parser.parse_args()
    try:
        entries = plan(args.vehicles_ide, args.assets,
                       json.loads(CATALOG.read_text(encoding="utf-8")), args.allow_experimental)
        replacements = {}
        for vehicle, files in entries:
            for path, name, digest in files:
                payload = path.read_bytes()
                if hashlib.sha256(payload).hexdigest() != digest:
                    raise ValueError("Asset changed during validation: " + name)
                replacements[name] = payload
            print(f"Selected {vehicle['id']}: {vehicle['name']}")
        rebuild(args.source_img, replacements, args.output_img)
        print(f"Built {args.output_img}; original unchanged. Test in a separate game installation.")
    except (OSError, ValueError, KeyError, struct.error) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
