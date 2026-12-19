"""Locating GTA San Andreas, checking its ASI loader and starting it.

The launcher never copies, patches or ships game files. It only looks at the
user's own installation and starts the user's own gta_sa.exe.
"""
from __future__ import annotations

import os
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

GAME_EXE = "gta_sa.exe"
# Files that load .asi plugins from scripts/ (Ultimate ASI Loader proxies and
# Silent's vorbisFile hook). The launcher detects them but never installs one.
ASI_LOADERS = ("dinput8.dll", "vorbisFile.dll", "dsound.dll", "winmm.dll", "version.dll", "d3d9.dll")
ASI_LOADER_HELP = "https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases"
LAUNCHER_DIR = "LivingWorld"


class GameError(RuntimeError):
    pass


def _find_case_insensitive(folder: Path, name: str) -> Path | None:
    direct = folder / name
    if direct.exists():
        return direct
    try:
        for child in folder.iterdir():
            if child.name.lower() == name.lower():
                return child
    except OSError:
        return None
    return None


@dataclass(frozen=True)
class GameInstall:
    root: Path
    exe: Path

    @property
    def scripts(self) -> Path:
        return self.root / "scripts"

    @property
    def data_dir(self) -> Path:
        """Launcher bookkeeping (state, backups, cached versions) inside the game folder."""
        return self.root / LAUNCHER_DIR

    def asi_loaders(self) -> list[str]:
        found = []
        for name in ASI_LOADERS:
            if _find_case_insensitive(self.root, name):
                # vorbisFile.dll is the game's own library unless the hook's companion exists.
                if name == "vorbisFile.dll" and not _find_case_insensitive(self.root, "vorbisHooked.dll"):
                    continue
                found.append(name)
        return found


def open_game(path: str | os.PathLike[str]) -> GameInstall:
    """Accept either the game folder or the path to gta_sa.exe."""
    candidate = Path(path).expanduser()
    if candidate.is_file():
        if candidate.name.lower() != GAME_EXE:
            raise GameError(f"{candidate.name} is not {GAME_EXE}")
        root = candidate.parent
        exe = candidate
    else:
        root = candidate
        found = _find_case_insensitive(root, GAME_EXE) if root.is_dir() else None
        if not found or not found.is_file():
            raise GameError(f"{GAME_EXE} not found in {root}")
        exe = found
    return GameInstall(root.resolve(), exe.resolve())


def is_game_running() -> bool:
    """True when gta_sa.exe is running (Windows only; elsewhere always False)."""
    if sys.platform != "win32":
        return False
    try:
        out = subprocess.run(
            ["tasklist", "/FI", f"IMAGENAME eq {GAME_EXE}", "/NH", "/FO", "CSV"],
            capture_output=True, text=True, timeout=10, check=False,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        ).stdout
    except (OSError, subprocess.SubprocessError):
        return False
    return GAME_EXE.lower() in out.lower()


def launch(game: GameInstall, args: list[str] | None = None, popen=subprocess.Popen) -> subprocess.Popen:
    """Start the user's gta_sa.exe from its own folder."""
    if sys.platform != "win32" and popen is subprocess.Popen:
        raise GameError("GTA San Andreas can only be launched on Windows")
    if is_game_running():
        raise GameError("GTA San Andreas is already running")
    return popen([str(game.exe), *(args or [])], cwd=str(game.root))
