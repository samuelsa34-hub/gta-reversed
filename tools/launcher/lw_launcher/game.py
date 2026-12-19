"""Locating GTA San Andreas, checking compatibility and starting it.

The launcher never copies, patches or ships game files. It only inspects the
user's own installation and starts the user's own gta_sa.exe.

Compatibility rules come from the engine README: GTA Reversed requires the
"Compact" gta_sa.exe, exactly 5,189,632 bytes; any other executable (1.0 US,
Steam, ...) gives random crashes. The launcher also checks that the file is a
32-bit x86 PE image, and identifies ASI loaders instead of trusting file names
(the dinput8.dll shipped in contrib/plugins.zip is a mouse fix, not a loader).
"""
from __future__ import annotations

import os
import struct
import subprocess
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path

GAME_EXE = "gta_sa.exe"
COMPACT_EXE_SIZE = 5_189_632
PE_MACHINE_I386 = 0x014C
LAUNCHER_DIR = "LivingWorld"
ENGINE_LOG = Path("logs") / "log.log"   # written by gta_reversed.asi at start-up (app_debug.cpp)
ASI_LOADER_HELP = "https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases"
# DLL names an ASI loader can use as a proxy. Presence alone proves nothing.
PROXY_DLLS = ("dinput8.dll", "dsound.dll", "winmm.dll", "version.dll", "d3d9.dll", "wininet.dll", "vorbisFile.dll")
LOADER_MARKERS = (b"ultimate asi loader", b"ultimate-asi-loader", b"asi loader", b"asiloader")
MAX_DLL_SCAN = 16 * 1024 * 1024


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


def pe_machine(path: Path) -> int | None:
    """COFF machine type of a PE file, or None if it isn't one."""
    try:
        with open(path, "rb") as handle:
            header = handle.read(64)
            if len(header) < 64 or header[:2] != b"MZ":
                return None
            offset = struct.unpack_from("<I", header, 0x3C)[0]
            if offset <= 0 or offset > 1 << 20:
                return None
            handle.seek(offset)
            pe = handle.read(6)
    except OSError:
        return None
    if len(pe) < 6 or pe[:4] != b"PE\x00\x00":
        return None
    return struct.unpack_from("<H", pe, 4)[0]


@dataclass(frozen=True)
class ExeCheck:
    compatible: bool
    size: int
    machine: int | None
    reasons: tuple[str, ...] = ()

    def describe(self) -> str:
        if self.compatible:
            return f"Compact gta_sa.exe ({self.size:,} bytes, x86)"
        return "INCOMPATIBLE gta_sa.exe: " + "; ".join(self.reasons)


def check_exe(path: Path) -> ExeCheck:
    reasons = []
    try:
        size = path.stat().st_size
    except OSError as exc:
        return ExeCheck(False, 0, None, (f"cannot read {path.name}: {exc}",))
    machine = pe_machine(path)
    if machine is None:
        reasons.append("not a Windows executable (no PE header)")
    elif machine != PE_MACHINE_I386:
        reasons.append(f"not a 32-bit x86 executable (machine 0x{machine:04x})")
    if size != COMPACT_EXE_SIZE:
        reasons.append(f"size is {size:,} bytes; GTA Reversed needs the Compact exe of {COMPACT_EXE_SIZE:,} bytes "
                       "(1.0 US, Steam and other versions crash at random)")
    return ExeCheck(not reasons, size, machine, tuple(reasons))


@dataclass(frozen=True)
class LoaderReport:
    loaders: tuple[str, ...] = ()        # identified ASI loaders
    unidentified: tuple[str, ...] = ()   # proxy-named DLLs that don't look like a loader
    notes: tuple[str, ...] = field(default_factory=tuple)

    @property
    def ok(self) -> bool:
        return bool(self.loaders)


def _looks_like_loader(path: Path) -> bool:
    try:
        if path.stat().st_size > MAX_DLL_SCAN:
            return False
        data = path.read_bytes().lower()
    except OSError:
        return False
    if pe_machine(path) != PE_MACHINE_I386:
        return False
    return any(marker in data for marker in LOADER_MARKERS)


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

    @property
    def engine_log(self) -> Path:
        return self.root / ENGINE_LOG

    def exe_check(self) -> ExeCheck:
        return check_exe(self.exe)

    def loader_report(self) -> LoaderReport:
        loaders, unidentified, notes = [], [], []
        hooked = _find_case_insensitive(self.root, "vorbisHooked.dll")
        for name in PROXY_DLLS:
            path = _find_case_insensitive(self.root, name)
            if not path:
                continue
            if name == "vorbisFile.dll":
                # Silent's ASI Loader replaces vorbisFile.dll and keeps the game's copy as vorbisHooked.dll.
                if hooked:
                    loaders.append("vorbisFile.dll (Silent's ASI Loader, vorbisHooked.dll present)")
                continue  # otherwise it is the game's own Ogg Vorbis library
            if _looks_like_loader(path):
                loaders.append(name)
            else:
                unidentified.append(name)
        if "dinput8.dll" in unidentified:
            notes.append("dinput8.dll is present but not identified as an ASI loader "
                         "(the one in contrib/plugins.zip is a mouse fix)")
        if not self.scripts.is_dir():
            notes.append("scripts/ folder is missing")
        return LoaderReport(tuple(loaders), tuple(unidentified), tuple(notes))

    def asi_loaders(self) -> list[str]:
        return list(self.loader_report().loaders)

    def other_plugins(self) -> list[str]:
        """Other .asi plugins in scripts/ (or the game folder) that will load alongside the engine."""
        found = []
        for folder in (self.scripts, self.root):
            if folder.is_dir():
                for child in sorted(folder.iterdir()):
                    if child.suffix.lower() == ".asi" and child.name.lower() != "gta_reversed.asi":
                        found.append(str(child.relative_to(self.root)).replace("\\", "/"))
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


def launch(game: GameInstall, args: list[str] | None = None, popen=subprocess.Popen,
           allow_incompatible: bool = False) -> subprocess.Popen:
    """Start the user's gta_sa.exe from its own folder."""
    if sys.platform != "win32" and popen is subprocess.Popen:
        raise GameError("GTA San Andreas can only be launched on Windows")
    check = game.exe_check()
    if not check.compatible and not allow_incompatible:
        raise GameError(check.describe())
    if is_game_running():
        raise GameError("GTA San Andreas is already running")
    return popen([str(game.exe), *(args or [])], cwd=str(game.root))


def wait_for_engine_log(game: GameInstall, started: float, timeout: float = 45.0,
                        sleep=time.sleep, clock=time.time) -> bool:
    """True once logs/log.log was written after ``started``: proof the engine ASI was loaded."""
    deadline = clock() + timeout
    while True:
        try:
            if game.engine_log.stat().st_mtime >= started - 1:
                return True
        except OSError:
            pass
        if clock() >= deadline:
            return False
        sleep(1.0)
