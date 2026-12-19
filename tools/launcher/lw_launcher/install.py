"""Installing, backing up, restoring and uninstalling the Living World engine.

Layout inside the game folder (all launcher data lives in ``LivingWorld/``):

    LivingWorld/state.json                 what is installed now
    LivingWorld/backups/<id>/backup.json   what an install replaced
    LivingWorld/backups/<id>/files/...     the replaced files, byte for byte
    LivingWorld/versions/<tag>/            verified copies of downloaded versions

Every install first backs up each file it will replace (or records that the file
did not exist), then writes each new file atomically. If anything fails half-way
the backup is restored automatically, so the game folder is never left mixed.
"""
from __future__ import annotations

import json
import os
import shutil
import time
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from typing import Any

from .game import GameError, GameInstall, is_game_running
from .manifest import (FileEntry, Manifest, ManifestError, load_manifest, safe_relative_path,
                       sha256_file, verify_tree)

STATE_FILE = "state.json"
BACKUPS = "backups"
VERSIONS = "versions"
MAX_BACKUPS = 20


class InstallError(RuntimeError):
    pass


def _utc() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


def _target(root: Path, rel: str) -> Path:
    return root.joinpath(*PurePosixPath(rel).parts)


def _atomic_copy(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    tmp = dst.with_name(dst.name + ".lwtmp")
    with open(src, "rb") as fin, open(tmp, "wb") as fout:
        shutil.copyfileobj(fin, fout, 1 << 20)
        fout.flush()
        os.fsync(fout.fileno())
    os.replace(tmp, dst)


def _write_json(path: Path, data: Any) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".lwtmp")
    tmp.write_bytes((json.dumps(data, indent=2, sort_keys=True) + "\n").encode("utf-8"))
    os.replace(tmp, path)


def _read_json(path: Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


@dataclass(frozen=True)
class InstalledState:
    version: str
    tag: str
    commit: str
    installed_utc: str
    backup_id: str
    files: tuple[FileEntry, ...]   # files the launcher owns (written by this install)

    def to_json(self) -> dict[str, Any]:
        return {
            "version": self.version, "tag": self.tag, "commit": self.commit,
            "installed_utc": self.installed_utc, "backup_id": self.backup_id,
            "files": [f.to_json() for f in self.files],
        }

    @staticmethod
    def from_json(data: dict[str, Any]) -> "InstalledState":
        try:
            return InstalledState(
                version=str(data["version"]), tag=str(data["tag"]), commit=str(data["commit"]),
                installed_utc=str(data.get("installed_utc", "")), backup_id=str(data.get("backup_id", "")),
                files=tuple(FileEntry(str(f["path"]), str(f["sha256"]), int(f["size"])) for f in data["files"]),
            )
        except (KeyError, TypeError, ValueError) as exc:
            raise InstallError(f"corrupt launcher state: {exc}") from exc


@dataclass(frozen=True)
class BackupInfo:
    id: str
    created_utc: str
    reason: str
    replaced_version: str   # version that was installed before (empty = none / vanilla)
    entries: int


class Installer:
    def __init__(self, game: GameInstall, running_check=is_game_running):
        self.game = game
        self._running = running_check

    # ---- paths -----------------------------------------------------------
    @property
    def data(self) -> Path:
        return self.game.data_dir

    @property
    def state_path(self) -> Path:
        return self.data / STATE_FILE

    def version_dir(self, tag: str) -> Path:
        if not tag or "/" in tag or "\\" in tag or tag in (".", ".."):
            raise InstallError(f"invalid tag {tag!r}")
        return self.data / VERSIONS / tag

    # ---- state -----------------------------------------------------------
    def state(self) -> InstalledState | None:
        if not self.state_path.exists():
            return None
        return InstalledState.from_json(_read_json(self.state_path))

    def verify(self) -> list[str]:
        """Check installed engine files against what the launcher wrote."""
        current = self.state()
        if current is None:
            return ["Living World engine is not installed"]
        problems = []
        for entry in current.files:
            target = _target(self.game.root, entry.path)
            if not target.is_file():
                problems.append(f"missing: {entry.path}")
            elif sha256_file(target) != entry.sha256:
                problems.append(f"modified: {entry.path}")
        return problems

    def _guard(self) -> None:
        if self._running():
            raise InstallError("close GTA San Andreas before changing its files")

    # ---- version cache ---------------------------------------------------
    def cache_version(self, manifest: Manifest, source_root: Path) -> Path:
        """Copy verified files of a version into LivingWorld/versions/<tag>/."""
        problems = verify_tree(manifest, source_root)
        if problems:
            raise InstallError("downloaded files failed verification: " + "; ".join(problems))
        dest = self.version_dir(manifest.tag)
        staging = dest.with_name(dest.name + ".lwtmp")
        shutil.rmtree(staging, ignore_errors=True)
        for entry in manifest.files:
            _atomic_copy(_target(source_root, entry.path), _target(staging / "files", entry.path))
        _write_json(staging / "manifest.json", manifest.to_json())
        shutil.rmtree(dest, ignore_errors=True)
        os.replace(staging, dest)
        return dest

    def cached_versions(self) -> list[Manifest]:
        root = self.data / VERSIONS
        result = []
        if root.is_dir():
            for child in root.iterdir():
                if child.name.endswith(".lwtmp") or not (child / "manifest.json").is_file():
                    continue
                try:
                    result.append(load_manifest(_read_json(child / "manifest.json")))
                except (ManifestError, OSError, json.JSONDecodeError):
                    continue
        return sorted(result, key=lambda m: m.version_key, reverse=True)

    def cached(self, tag: str) -> Manifest:
        path = self.version_dir(tag) / "manifest.json"
        if not path.is_file():
            raise InstallError(f"version {tag} is not in the local cache")
        return load_manifest(_read_json(path))

    # ---- backups ---------------------------------------------------------
    def backups(self) -> list[BackupInfo]:
        root = self.data / BACKUPS
        result = []
        if root.is_dir():
            for child in sorted(root.iterdir(), reverse=True):
                meta = child / "backup.json"
                if not meta.is_file():
                    continue
                try:
                    data = _read_json(meta)
                    prev = data.get("previous_state") or {}
                    result.append(BackupInfo(data["id"], data["created_utc"], data.get("reason", ""),
                                             str(prev.get("version", "")), len(data["entries"])))
                except (KeyError, OSError, json.JSONDecodeError):
                    continue
        return result

    def _new_backup_id(self) -> str:
        base = time.strftime("%Y%m%d-%H%M%S", time.gmtime())
        root = self.data / BACKUPS
        candidate, n = base, 1
        while (root / candidate).exists():
            n += 1
            candidate = f"{base}-{n}"
        return candidate

    def create_backup(self, paths: list[str], reason: str) -> str:
        """Back up the given relative paths (existing or not) and the current state."""
        backup_id = self._new_backup_id()
        folder = self.data / BACKUPS / backup_id
        entries = []
        for rel in paths:
            src = _target(self.game.root, rel)
            if src.is_file():
                _atomic_copy(src, _target(folder / "files", rel))
                entries.append({"path": rel, "existed": True, "sha256": sha256_file(src)})
            else:
                entries.append({"path": rel, "existed": False})
        current = self.state()
        _write_json(folder / "backup.json", {
            "id": backup_id, "created_utc": _utc(), "reason": reason, "entries": entries,
            "previous_state": current.to_json() if current else None,
        })
        self._prune_backups()
        return backup_id

    def _prune_backups(self) -> None:
        infos = self.backups()
        for info in infos[MAX_BACKUPS:]:
            shutil.rmtree(self.data / BACKUPS / info.id, ignore_errors=True)

    def restore(self, backup_id: str) -> InstalledState | None:
        """Put every file recorded in a backup back as it was, and its launcher state."""
        self._guard()
        if not backup_id or "/" in backup_id or "\\" in backup_id or backup_id in (".", ".."):
            raise InstallError(f"unknown backup {backup_id!r}")
        folder = self.data / BACKUPS / backup_id
        meta = folder / "backup.json"
        if not meta.is_file():
            raise InstallError(f"unknown backup {backup_id!r}")
        data = _read_json(meta)
        # Validate every saved copy before touching the game folder.
        for entry in data["entries"]:
            rel = entry["path"]
            safe_relative_path(rel)
            if entry["existed"]:
                saved = _target(folder / "files", rel)
                if not saved.is_file() or sha256_file(saved) != entry["sha256"]:
                    raise InstallError(f"backup {backup_id} is damaged: {rel}")
        for entry in data["entries"]:
            rel = entry["path"]
            dst = _target(self.game.root, rel)
            if entry["existed"]:
                _atomic_copy(_target(folder / "files", rel), dst)
            elif dst.exists():
                dst.unlink()
        previous = data.get("previous_state")
        if previous:
            state = InstalledState.from_json(previous)
            _write_json(self.state_path, state.to_json())
            return state
        if self.state_path.exists():
            self.state_path.unlink()
        return None

    # ---- install / uninstall ---------------------------------------------
    def install(self, manifest: Manifest, source_root: Path | None = None, reason: str = "install") -> InstalledState:
        """Install a version from ``source_root`` (default: its verified cache folder)."""
        self._guard()
        if not manifest.validation.ci:
            raise InstallError(f"{manifest.tag} has not passed CI validation; refusing to install")
        if source_root is None:
            source_root = self.version_dir(manifest.tag) / "files"
        problems = verify_tree(manifest, source_root)
        if problems:
            raise InstallError("version files failed verification: " + "; ".join(problems))

        previous = self.state()
        writes: list[FileEntry] = []
        for entry in manifest.files:
            dst = _target(self.game.root, entry.path)
            if entry.preserve_existing and dst.exists():
                continue  # keep the user's own configuration
            writes.append(entry)
        # Files owned by the previous install that the new version no longer ships.
        stale = [f.path for f in (previous.files if previous else ())
                 if manifest.file(f.path) is None]
        backup_id = self.create_backup([e.path for e in writes] + stale, reason)
        try:
            for entry in writes:
                _atomic_copy(_target(source_root, entry.path), _target(self.game.root, entry.path))
            for rel in stale:
                path = _target(self.game.root, rel)
                if path.exists():
                    path.unlink()
            installed = verify_tree(manifest, self.game.root, writes)
            if installed:
                raise InstallError("installed files failed verification: " + "; ".join(installed))
            state = InstalledState(manifest.version, manifest.tag, manifest.commit, _utc(), backup_id, tuple(writes))
            _write_json(self.state_path, state.to_json())
            return state
        except Exception:
            self.restore(backup_id)
            raise

    def uninstall(self) -> str:
        """Remove launcher-owned engine files, keeping a backup of them. Returns the backup id."""
        self._guard()
        current = self.state()
        if current is None:
            raise InstallError("Living World engine is not installed")
        paths = [f.path for f in current.files]
        backup_id = self.create_backup(paths, "uninstall")
        for rel in paths:
            path = _target(self.game.root, rel)
            if path.exists():
                path.unlink()
        self.state_path.unlink()
        return backup_id


def require_game(path: str) -> GameInstall:
    from .game import open_game
    try:
        return open_game(path)
    except GameError as exc:
        raise InstallError(str(exc)) from exc
