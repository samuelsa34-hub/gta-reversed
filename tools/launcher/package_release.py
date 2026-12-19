#!/usr/bin/env python3
"""Package a CI-validated engine build as a launcher release.

Produces, in --out:
  living-world-engine-<version>.zip   scripts/gta_reversed.asi (+ .pdb, + default .ini)
  living-world-manifest.json          files, sizes, SHA-256, commit, validation
  SHA256SUMS                          archive and manifest hashes (sha256sum format)

Only the engine module built from this repository and its default config are
packaged; anything else in --bin is ignored. No GTA file can enter a release.
"""
from __future__ import annotations

import argparse
import sys
import time
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from lw_launcher.manifest import (MANIFEST_ASSET, SUMS_ASSET, TAG_PREFIX, FileEntry, Manifest,  # noqa: E402
                                  Validation, format_sums, load_manifest, parse_sums, sha256_bytes,
                                  sha256_file)

ENGINE = "gta_reversed.asi"
SYMBOLS = "gta_reversed.pdb"
FIXED_TIME = (2020, 1, 1, 0, 0, 0)


def build(bin_dir: Path, ini: Path | None, version: str, commit: str, branch: str, checks: list[str],
          run_url: str, out: Path, include_pdb: bool = True) -> Manifest:
    sources: list[tuple[str, Path, bool]] = []
    engine = bin_dir / ENGINE
    if not engine.is_file():
        raise SystemExit(f"{engine} not found: build the engine first")
    sources.append((f"scripts/{ENGINE}", engine, False))
    if include_pdb and (bin_dir / SYMBOLS).is_file():
        sources.append((f"scripts/{SYMBOLS}", bin_dir / SYMBOLS, False))
    if ini is not None:
        sources.append(("scripts/gta-reversed.ini", ini, True))

    out.mkdir(parents=True, exist_ok=True)
    archive_name = f"living-world-engine-{version}.zip"
    archive = out / archive_name
    entries = []
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for rel, src, preserve in sources:
            info = zipfile.ZipInfo(rel, date_time=FIXED_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            zf.writestr(info, src.read_bytes())
            entries.append(FileEntry(rel, sha256_file(src), src.stat().st_size, preserve))

    manifest = Manifest(
        version=version, tag=TAG_PREFIX + version, commit=commit, branch=branch,
        created_utc=time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), configuration="Release",
        files=tuple(entries), validation=Validation(ci=True, checks=tuple(checks), in_game=False, workflow_run=run_url),
        archive_name=archive_name, archive_sha256=sha256_file(archive), archive_size=archive.stat().st_size,
        notes="Passed CI (Windows builds, static analysis, automated tests). Not validated in game.",
    )
    text = manifest.dumps()
    load_manifest(text)  # the launcher must accept what we publish
    (out / MANIFEST_ASSET).write_bytes(text.encode("utf-8"))  # exact bytes: no CRLF on Windows
    (out / SUMS_ASSET).write_bytes(format_sums([
        (archive_name, manifest.archive_sha256),
        (MANIFEST_ASSET, sha256_bytes(text.encode("utf-8"))),
    ]).encode("utf-8"))
    return manifest


def verify(out: Path) -> list[str]:
    """Re-check a packaged release exactly as the launcher will."""
    from lw_launcher.releases import ReleaseError, extract_verified
    import tempfile
    problems = []
    manifest_bytes = (out / MANIFEST_ASSET).read_bytes()
    manifest = load_manifest(manifest_bytes)
    sums = parse_sums((out / SUMS_ASSET).read_text(encoding="utf-8"))
    archive = out / manifest.archive_name
    if sums.get(manifest.archive_name) != sha256_file(archive) or manifest.archive_sha256 != sha256_file(archive):
        problems.append("archive hash mismatch")
    if sums.get(MANIFEST_ASSET) != sha256_bytes(manifest_bytes):
        problems.append("manifest hash mismatch")
    with tempfile.TemporaryDirectory() as tmp:
        try:
            extract_verified(archive, manifest, Path(tmp) / "files")
        except ReleaseError as exc:
            problems.append(str(exc))
    return problems


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("--bin", required=True, type=Path)
    b.add_argument("--ini", type=Path)
    b.add_argument("--version", required=True)
    b.add_argument("--commit", required=True)
    b.add_argument("--branch", required=True)
    b.add_argument("--check", action="append", default=[])
    b.add_argument("--run-url", default="")
    b.add_argument("--out", required=True, type=Path)
    b.add_argument("--no-pdb", action="store_true")
    v = sub.add_parser("verify")
    v.add_argument("--out", required=True, type=Path)
    args = p.parse_args(argv)
    if args.cmd == "build":
        m = build(args.bin, args.ini, args.version, args.commit, args.branch, args.check,
                  args.run_url, args.out, not args.no_pdb)
        print(f"{m.tag}: {len(m.files)} files, archive {m.archive_sha256}")
        return 0
    problems = verify(args.out)
    print("release verified" if not problems else "\n".join(problems))
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main())
