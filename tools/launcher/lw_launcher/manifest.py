"""Release manifest: what a Living World engine build contains and how to check it.

A manifest is published next to each release archive. It lists every file of the
archive with its SHA-256 and size, the archive's own SHA-256, the exact commit it
was built from and which checks passed. The launcher refuses anything that does
not match it byte for byte.

Only engine files produced by this repository may appear in a manifest. Paths are
restricted to the game's ``scripts/`` folder and to a few extensions, so a
manifest can never overwrite gta_sa.exe, game archives or any original asset.
"""
from __future__ import annotations

import hashlib
import json
import re
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath
from typing import Any, Iterable

SCHEMA = 1
PRODUCT = "living-world-engine"
MANIFEST_ASSET = "living-world-manifest.json"
SUMS_ASSET = "SHA256SUMS"
TAG_PREFIX = "lw-engine-v"

ALLOWED_ROOT = "scripts"
ALLOWED_SUFFIXES = {".asi", ".pdb", ".ini"}
MAX_FILE_SIZE = 512 * 1024 * 1024
_SHA = re.compile(r"^[0-9a-f]{64}$")
_COMMIT = re.compile(r"^[0-9a-f]{40}$")
_VERSION = re.compile(r"^\d+\.\d+\.\d+$")


class ManifestError(ValueError):
    """The manifest is malformed, unsafe or does not match the files."""


def sha256_file(path: Path, chunk: int = 1 << 20) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        while block := handle.read(chunk):
            digest.update(block)
    return digest.hexdigest()


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def safe_relative_path(raw: str) -> PurePosixPath:
    """Validate a manifest path. Only ``scripts/<name>.<asi|pdb|ini>`` is allowed."""
    if not isinstance(raw, str) or not raw or "\\" in raw or "\x00" in raw:
        raise ManifestError(f"invalid path {raw!r}")
    path = PurePosixPath(raw)
    if path.is_absolute() or ":" in raw:
        raise ManifestError(f"absolute path refused: {raw!r}")
    if any(part in ("", ".", "..") for part in path.parts):
        raise ManifestError(f"path traversal refused: {raw!r}")
    if len(path.parts) != 2 or path.parts[0].lower() != ALLOWED_ROOT:
        raise ManifestError(f"only files directly in scripts/ may be installed: {raw!r}")
    if path.suffix.lower() not in ALLOWED_SUFFIXES:
        raise ManifestError(f"file type not allowed: {raw!r}")
    return path


def parse_version(text: str) -> tuple[int, int, int]:
    if not isinstance(text, str) or not _VERSION.match(text):
        raise ManifestError(f"invalid version {text!r}")
    major, minor, patch = (int(x) for x in text.split("."))
    return major, minor, patch


@dataclass(frozen=True)
class FileEntry:
    path: str
    sha256: str
    size: int
    preserve_existing: bool = False  # user-editable config: never overwrite an existing copy

    def to_json(self) -> dict[str, Any]:
        data: dict[str, Any] = {"path": self.path, "sha256": self.sha256, "size": self.size}
        if self.preserve_existing:
            data["preserve_existing"] = True
        return data


@dataclass(frozen=True)
class Validation:
    ci: bool
    checks: tuple[str, ...] = ()
    in_game: bool = False
    workflow_run: str = ""


@dataclass(frozen=True)
class Manifest:
    version: str
    tag: str
    commit: str
    branch: str
    created_utc: str
    configuration: str
    files: tuple[FileEntry, ...]
    validation: Validation
    archive_name: str = ""
    archive_sha256: str = ""
    archive_size: int = 0
    notes: str = ""
    extra: dict[str, Any] = field(default_factory=dict)

    @property
    def version_key(self) -> tuple[int, int, int]:
        return parse_version(self.version)

    def file(self, path: str) -> FileEntry | None:
        for entry in self.files:
            if entry.path.lower() == path.lower():
                return entry
        return None

    def to_json(self) -> dict[str, Any]:
        return {
            "schema": SCHEMA,
            "product": PRODUCT,
            "version": self.version,
            "tag": self.tag,
            "commit": self.commit,
            "branch": self.branch,
            "created_utc": self.created_utc,
            "build": {"configuration": self.configuration},
            "validation": {
                "ci": self.validation.ci,
                "checks": list(self.validation.checks),
                "in_game": self.validation.in_game,
                "workflow_run": self.validation.workflow_run,
            },
            "archive": {"name": self.archive_name, "sha256": self.archive_sha256, "size": self.archive_size},
            "files": [entry.to_json() for entry in self.files],
            "notes": self.notes,
        }

    def dumps(self) -> str:
        return json.dumps(self.to_json(), indent=2, sort_keys=True) + "\n"


def _require(data: dict[str, Any], key: str, kind: type) -> Any:
    if key not in data or not isinstance(data[key], kind) or isinstance(data[key], bool) and kind is not bool:
        raise ManifestError(f"missing or invalid field {key!r}")
    return data[key]


def load_manifest(data: dict[str, Any] | str | bytes) -> Manifest:
    """Parse and fully validate a manifest. Raises ManifestError on any problem."""
    if isinstance(data, (str, bytes)):
        try:
            data = json.loads(data)
        except json.JSONDecodeError as exc:
            raise ManifestError(f"manifest is not JSON: {exc}") from exc
    if not isinstance(data, dict):
        raise ManifestError("manifest must be an object")
    if data.get("schema") != SCHEMA:
        raise ManifestError(f"unsupported manifest schema {data.get('schema')!r}")
    if data.get("product") != PRODUCT:
        raise ManifestError("manifest is not for the Living World engine")
    version = _require(data, "version", str)
    parse_version(version)
    tag = _require(data, "tag", str)
    if tag != TAG_PREFIX + version:
        raise ManifestError(f"tag {tag!r} does not match version {version!r}")
    commit = _require(data, "commit", str)
    if not _COMMIT.match(commit):
        raise ManifestError("commit must be a full 40-character SHA")
    branch = _require(data, "branch", str)
    created = _require(data, "created_utc", str)
    build = _require(data, "build", dict)
    configuration = _require(build, "configuration", str)
    raw_validation = _require(data, "validation", dict)
    validation = Validation(
        ci=bool(raw_validation.get("ci") is True),
        checks=tuple(str(x) for x in raw_validation.get("checks", []) if isinstance(x, str)),
        in_game=bool(raw_validation.get("in_game") is True),
        workflow_run=str(raw_validation.get("workflow_run", "")),
    )
    archive = data.get("archive") or {}
    if not isinstance(archive, dict):
        raise ManifestError("archive must be an object")
    archive_sha = archive.get("sha256", "")
    if archive_sha and not _SHA.match(archive_sha):
        raise ManifestError("archive sha256 is invalid")
    raw_files = _require(data, "files", list)
    if not raw_files:
        raise ManifestError("manifest lists no files")
    files: list[FileEntry] = []
    seen: set[str] = set()
    for item in raw_files:
        if not isinstance(item, dict):
            raise ManifestError("file entry must be an object")
        path = safe_relative_path(item.get("path"))
        key = str(path).lower()
        if key in seen:
            raise ManifestError(f"duplicate file {path}")
        seen.add(key)
        digest = item.get("sha256")
        if not isinstance(digest, str) or not _SHA.match(digest):
            raise ManifestError(f"invalid sha256 for {path}")
        size = item.get("size")
        if not isinstance(size, int) or isinstance(size, bool) or not 0 <= size <= MAX_FILE_SIZE:
            raise ManifestError(f"invalid size for {path}")
        files.append(FileEntry(str(path), digest, size, bool(item.get("preserve_existing") is True)))
    if not any(PurePosixPath(f.path).suffix.lower() == ".asi" for f in files):
        raise ManifestError("manifest contains no .asi engine module")
    return Manifest(
        version=version, tag=tag, commit=commit, branch=branch, created_utc=created,
        configuration=configuration, files=tuple(files), validation=validation,
        archive_name=str(archive.get("name", "")), archive_sha256=archive_sha,
        archive_size=int(archive.get("size", 0) or 0), notes=str(data.get("notes", "")),
    )


def verify_tree(manifest: Manifest, root: Path, entries: Iterable[FileEntry] | None = None) -> list[str]:
    """Return a list of problems for files under ``root`` (empty list = all good)."""
    problems: list[str] = []
    for entry in entries if entries is not None else manifest.files:
        target = root.joinpath(*PurePosixPath(entry.path).parts)
        if not target.is_file():
            problems.append(f"missing: {entry.path}")
            continue
        if target.stat().st_size != entry.size:
            problems.append(f"size mismatch: {entry.path}")
            continue
        if sha256_file(target) != entry.sha256:
            problems.append(f"sha256 mismatch: {entry.path}")
    return problems


def format_sums(entries: Iterable[tuple[str, str]]) -> str:
    """sha256sum-compatible text: '<hash>  <name>' per line."""
    return "".join(f"{digest}  {name}\n" for name, digest in entries)


def parse_sums(text: str) -> dict[str, str]:
    result: dict[str, str] = {}
    for line in text.splitlines():
        if not line.strip():
            continue
        digest, sep, name = line.partition("  ")
        if not sep or not _SHA.match(digest) or not name:
            raise ManifestError(f"invalid SHA256SUMS line: {line!r}")
        result[name.lstrip("*")] = digest
    return result
