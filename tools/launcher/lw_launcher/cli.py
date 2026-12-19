"""Command line for the Living World launcher.

    python -m lw_launcher --game "C:\\Games\\GTA San Andreas" status
    python -m lw_launcher --game ... update          # download + install latest validated build
    python -m lw_launcher --game ... install lw-engine-v0.3.12
    python -m lw_launcher --game ... install-local path\\to\\release-folder
    python -m lw_launcher --game ... backups | restore <id> | uninstall | verify | launch
"""
from __future__ import annotations

import argparse
import json
import os
import secrets
import sys
from pathlib import Path

from . import __version__

from .game import ASI_LOADER_HELP, MODES, GameError, launch, open_game, wait_for_session
from .install import Installer, InstallError
from .manifest import MANIFEST_ASSET, ManifestError, load_manifest
from .releases import DEFAULT_BRANCH, DEFAULT_REPO, ReleaseClient, ReleaseError, fetch_into_cache

IN_GAME_WARNING = ("Note: this build passed CI (compilation and automated tests). "
                   "That is not an in-game validation.")


def config_path() -> Path:
    base = os.environ.get("APPDATA") or os.environ.get("XDG_CONFIG_HOME") or str(Path.home() / ".config")
    return Path(base) / "LivingWorldLauncher" / "config.json"


def load_config() -> dict:
    try:
        return json.loads(config_path().read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}


def save_config(data: dict) -> None:
    path = config_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(prog="lw_launcher", description="Living World launcher for GTA San Andreas")
    p.add_argument("--game", help="GTA San Andreas folder or gta_sa.exe (remembered)")
    p.add_argument("--repo", default=None, help=f"GitHub repository (default {DEFAULT_REPO})")
    p.add_argument("--branch", default=None, help=f"accepted build branch (default {DEFAULT_BRANCH})")
    p.add_argument("--allow-incompatible-exe", action="store_true",
                   help="install/launch even if gta_sa.exe is not the Compact exe (expect crashes)")
    p.add_argument("--accept-new-exe", action="store_true",
                   help="accept a gta_sa.exe whose SHA-256 differs from the one pinned earlier")
    p.add_argument("--require-attestation", action="store_true",
                   help="refuse downloads whose GitHub attestation cannot be verified (needs the gh CLI)")
    p.add_argument("--version", action="version", version=f"%(prog)s {__version__}")
    sub = p.add_subparsers(dest="command", required=True)
    sub.add_parser("status", help="show installation, ASI loader and backups")
    sub.add_parser("releases", help="list CI-validated releases on GitHub")
    sub.add_parser("cached", help="list versions kept locally for rollback")
    sub.add_parser("update", help="download and install the latest validated release")
    inst = sub.add_parser("install", help="install a validated release by tag (downloads if needed)")
    inst.add_argument("tag")
    local = sub.add_parser("install-local", help="install from a folder holding a manifest and files")
    local.add_argument("folder")
    sub.add_parser("verify", help="check installed engine files")
    sub.add_parser("backups", help="list backups")
    rest = sub.add_parser("restore", help="restore a backup (default: the latest)")
    rest.add_argument("backup_id", nargs="?")
    rest.add_argument("--include-debug-state", action="store_true",
                      help="also restore DebugModules.json (Living World data) saved with the backup")
    sub.add_parser("uninstall", help="remove engine files (a backup is kept)")
    run = sub.add_parser("launch", help="verify, then start gta_sa.exe")
    run.add_argument("--skip-verify", action="store_true")
    run.add_argument("--no-wait", action="store_true", help="don't wait for the engine's session confirmation")
    run.add_argument("--safe-mode", action="store_true",
                     help="start with every Living World module off (engine runs like the original)")
    run.add_argument("--mode", choices=MODES, help="override the Living World mode for this run")
    run.add_argument("game_args", nargs=argparse.REMAINDER)
    return p


def main(argv: list[str] | None = None, out=sys.stdout) -> int:
    args = build_parser().parse_args(argv)
    cfg = load_config()
    say = lambda *a: print(*a, file=out)
    repo = args.repo or cfg.get("repo") or DEFAULT_REPO
    branch = args.branch or cfg.get("branch") or DEFAULT_BRANCH
    client = ReleaseClient(repo, branch)
    try:
        if args.command == "releases":
            for release, manifest in client.validated():
                say(f"{release.tag}  commit {manifest.commit[:7]}  {manifest.created_utc}  "
                    f"in-game validated: {'yes' if manifest.validation.in_game else 'no'}")
            return 0
        game_path = args.game or cfg.get("game")
        if not game_path:
            say("Give the game folder once with --game <folder>.")
            return 2
        game = open_game(game_path)
        if args.game:
            cfg["game"] = str(game.root)
            save_config(cfg)
        installer = Installer(game, allow_incompatible_exe=args.allow_incompatible_exe)

        if args.command == "status":
            state = installer.state()
            say(f"Game: {game.root}")
            say(f"Executable: {game.exe_check().describe()}")
            say(f"Engine: {state.tag + ' (' + state.commit[:7] + ')' if state else 'not installed'}")
            report = game.loader_report()
            say(f"ASI loader: {', '.join(report.loaders) if report.loaders else 'none found - install one yourself: ' + ASI_LOADER_HELP}")
            for note in report.notes:
                say(f"  note: {note}")
            plugins = game.other_plugins()
            if plugins:
                say("Other ASI plugins (load with the engine, not tested together): " + ", ".join(plugins))
            journal = installer.pending()
            if journal:
                say(f"INTERRUPTED operation '{journal.get('op')}' detected; it will be rolled back "
                    f"from backup {journal.get('backup_id')} before the next change.")
            if state:
                problems = installer.verify()
                say("Files: OK" if not problems else "Files: " + "; ".join(problems))
            say(f"Backups: {len(installer.backups())}  Cached versions: {len(installer.cached_versions())}")
        elif args.command == "cached":
            for m in installer.cached_versions():
                say(f"{m.tag}  commit {m.commit[:7]}  {m.created_utc}")
        elif args.command in ("update", "install"):
            tag = getattr(args, "tag", None)
            current = installer.state()
            if tag is None:
                _, latest = client.latest()
                if current and current.tag == latest.tag and not installer.verify():
                    say(f"Already up to date: {latest.tag}")
                    return 0
                tag = latest.tag
            try:
                manifest = installer.cached(tag)
            except InstallError:
                say(f"Downloading {tag} ...")
                manifest = fetch_into_cache(client, installer, tag,
                                            require_attestation=args.require_attestation, log=say)
            say(f"Executable fingerprint: {installer.check_exe_fingerprint(args.accept_new_exe)}")
            state = installer.install(manifest, reason=args.command)
            say(f"Installed {state.tag} (commit {state.commit[:7]}); backup {state.backup_id}")
            say(IN_GAME_WARNING)
        elif args.command == "install-local":
            folder = Path(args.folder)
            manifest = load_manifest((folder / MANIFEST_ASSET).read_bytes())
            files = folder / "files" if (folder / "files").is_dir() else folder
            installer.cache_version(manifest, files)
            say(f"Executable fingerprint: {installer.check_exe_fingerprint(args.accept_new_exe)}")
            state = installer.install(manifest, reason="install-local")
            say(f"Installed {state.tag} from {folder}; backup {state.backup_id}")
            say(IN_GAME_WARNING)
        elif args.command == "verify":
            problems = installer.verify()
            say("All engine files match." if not problems else "\n".join(problems))
            return 0 if not problems else 1
        elif args.command == "backups":
            for b in installer.backups():
                say(f"{b.id}  {b.created_utc}  {b.reason}  files {b.entries}  previous {b.replaced_version or 'none'}")
        elif args.command == "restore":
            backups = installer.backups()
            backup_id = args.backup_id or (backups[0].id if backups else None)
            if not backup_id:
                say("No backup to restore.")
                return 1
            state = installer.restore(backup_id, include_debug_state=args.include_debug_state)
            say(f"Restored backup {backup_id}; engine now {state.tag if state else 'not installed'}")
        elif args.command == "uninstall":
            say(f"Engine files removed; backup {installer.uninstall()}")
        elif args.command == "launch":
            if not args.skip_verify:
                problems = installer.verify()
                if problems:
                    say("Refusing to launch: " + "; ".join(problems) + " (use --skip-verify to override)")
                    return 1
            if not game.asi_loaders():
                say(f"Warning: no ASI loader identified; the engine may not load. See {ASI_LOADER_HELP}")
            if game.exe_check().compatible:
                installer.check_exe_fingerprint(args.accept_new_exe)
            nonce = secrets.token_hex(16)
            process = launch(game, [a for a in args.game_args if a != "--"],
                             allow_incompatible=args.allow_incompatible_exe, nonce=nonce,
                             safe_mode=args.safe_mode, mode=args.mode)
            say(f"GTA San Andreas started (pid {process.pid})" + (" in SAFE MODE." if args.safe_mode else "."))
            if not args.no_wait:
                result = wait_for_session(game, process, nonce)
                if result.confirmed:
                    say(f"Engine confirmed for this session: {result.reason}.")
                else:
                    say(f"Warning: {result.reason}.")
                    return 1
        return 0
    except (GameError, InstallError, ReleaseError, ManifestError, OSError) as exc:
        say(f"Error: {exc}")
        return 1


def entry() -> None:
    """Console/zipapp entry point: the window without arguments, the CLI otherwise."""
    if len(sys.argv) == 1:
        from .gui import run
        sys.exit(run())
    sys.exit(main())
