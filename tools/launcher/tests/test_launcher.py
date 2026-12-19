import io
import json
import shutil
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import package_release  # noqa: E402
from lw_launcher import cli, game as game_mod, install as install_mod  # noqa: E402
from lw_launcher.game import GameError, launch, open_game  # noqa: E402
from lw_launcher.install import Installer, InstallError  # noqa: E402
from lw_launcher.manifest import (MANIFEST_ASSET, SUMS_ASSET, ManifestError, load_manifest,  # noqa: E402
                                  safe_relative_path, sha256_bytes)
from lw_launcher.releases import ReleaseClient, ReleaseError, extract_verified, fetch_into_cache  # noqa: E402

COMMIT = "a" * 40
BRANCH = "living-world/engine-v0.2"


def make_bin(folder: Path, payload: bytes, pdb: bytes | None = b"PDB") -> Path:
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "gta_reversed.asi").write_bytes(payload)
    if pdb is not None:
        (folder / "gta_reversed.pdb").write_bytes(pdb)
    (folder / "gta_reversed.lib").write_bytes(b"ignored")  # must never be packaged
    return folder


def make_release(tmp: Path, version: str, payload: bytes, ini: bytes = b"[x]\n", pdb=b"PDB", branch=BRANCH):
    bin_dir = make_bin(tmp / f"bin-{version}", payload, pdb)
    ini_path = tmp / f"ini-{version}.ini"
    ini_path.write_bytes(ini)
    out = tmp / f"out-{version}"
    manifest = package_release.build(bin_dir, ini_path, version, COMMIT, branch, ["Build"], "", out)
    return out, manifest


def fake_pe(size: int, machine: int = 0x14C, marker: bytes = b"", characteristics: int = 0,
            magic: int = 0, subsystem: int = 0) -> bytes:
    """A tiny PE-shaped file: MZ header, e_lfanew -> PE signature, COFF and optional header
    fields (0 = left blank), an optional marker string, padded to size."""
    import struct
    head = bytearray(b"MZ" + b"\0" * 62)
    struct.pack_into("<I", head, 0x3C, 0x80)
    pe = bytearray(b"PE\0\0" + b"\0" * 90)
    struct.pack_into("<H", pe, 4, machine)
    struct.pack_into("<H", pe, 22, characteristics)
    struct.pack_into("<H", pe, 24, magic)
    struct.pack_into("<H", pe, 24 + 68, subsystem)
    body = bytes(head) + b"\0" * (0x80 - 64) + bytes(pe) + marker
    return body + b"\0" * max(0, size - len(body))


COMPACT = 5_189_632


def make_game(tmp: Path) -> Path:
    root = tmp / "GTA San Andreas"
    (root / "scripts").mkdir(parents=True)
    (root / "gta_sa.exe").write_bytes(fake_pe(COMPACT))
    (root / "models").mkdir()
    (root / "models" / "gta3.img").write_bytes(b"original asset")
    return root


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, True)
        self.root = make_game(self.tmp)
        self.game = open_game(self.root)
        self.installer = Installer(self.game, running_check=lambda: False)

    def install_version(self, version, payload, **kw):
        out, manifest = make_release(self.tmp, version, payload, **kw)
        files = self.tmp / f"x-{version}"
        extract_verified(out / manifest.archive_name, manifest, files)
        self.installer.cache_version(manifest, files)
        return self.installer.install(manifest), manifest


class ManifestTests(Base):
    def test_unsafe_paths_are_refused(self):
        for bad in ("../gta_sa.exe", "/scripts/a.asi", "C:/x.asi", "scripts\\a.asi", "gta_sa.exe",
                    "models/gta3.img", "scripts/sub/a.asi", "scripts/a.dll", "scripts/../a.asi", ""):
            with self.subTest(bad=bad), self.assertRaises(ManifestError):
                safe_relative_path(bad)
        self.assertEqual(str(safe_relative_path("scripts/gta_reversed.asi")), "scripts/gta_reversed.asi")

    def test_package_contains_only_engine_files(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine")
        names = zipfile.ZipFile(out / manifest.archive_name).namelist()
        self.assertEqual(sorted(names), ["scripts/gta-reversed.ini", "scripts/gta_reversed.asi", "scripts/gta_reversed.pdb"])
        self.assertTrue(manifest.file("scripts/gta-reversed.ini").preserve_existing)
        self.assertFalse(manifest.validation.in_game)
        self.assertEqual(package_release.verify(out), [])

    def test_package_is_reproducible(self):
        a, ma = make_release(self.tmp / "a", "0.3.1", b"engine")
        b, mb = make_release(self.tmp / "b", "0.3.1", b"engine")
        self.assertEqual(ma.archive_sha256, mb.archive_sha256)

    def test_tampering_is_detected(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine")
        with zipfile.ZipFile(out / manifest.archive_name, "a") as zf:
            zf.writestr("scripts/evil.asi", b"x")
        self.assertTrue(package_release.verify(out))

    def test_manifest_field_checks(self):
        out, _ = make_release(self.tmp, "0.3.1", b"engine")
        good = json.loads((out / MANIFEST_ASSET).read_text())
        for mutate in (lambda d: d.update(tag="lw-engine-v9.9.9"),
                       lambda d: d.update(commit="abc"),
                       lambda d: d.update(schema=2),
                       lambda d: d["files"].append(dict(d["files"][0])),
                       lambda d: d.update(files=[f for f in d["files"] if not f["path"].endswith(".asi")]),
                       lambda d: d["files"][0].update(sha256="zz")):
            data = json.loads(json.dumps(good))
            mutate(data)
            with self.assertRaises(ManifestError):
                load_manifest(data)


class InstallTests(Base):
    def test_install_backs_up_and_verifies(self):
        old = self.root / "scripts" / "gta_reversed.asi"
        old.write_bytes(b"user's previous build")
        state, _ = self.install_version("0.3.1", b"engine v1")
        self.assertEqual(old.read_bytes(), b"engine v1")
        self.assertEqual(self.installer.verify(), [])
        backups = self.installer.backups()
        self.assertEqual(len(backups), 1)
        saved = self.root / "LivingWorld" / "backups" / backups[0].id / "files" / "scripts" / "gta_reversed.asi"
        self.assertEqual(saved.read_bytes(), b"user's previous build")
        # Original assets are never touched.
        self.assertEqual((self.root / "models" / "gta3.img").read_bytes(), b"original asset")
        self.assertEqual((self.root / "gta_sa.exe").read_bytes(), fake_pe(COMPACT))

    def test_verify_detects_modification(self):
        self.install_version("0.3.1", b"engine v1")
        (self.root / "scripts" / "gta_reversed.asi").write_bytes(b"changed")
        self.assertEqual(self.installer.verify(), ["modified: scripts/gta_reversed.asi"])

    def test_user_config_is_preserved(self):
        ini = self.root / "scripts" / "gta-reversed.ini"
        ini.write_text("user settings")
        state, _ = self.install_version("0.3.1", b"engine v1")
        self.assertEqual(ini.read_text(), "user settings")
        self.assertNotIn("scripts/gta-reversed.ini", [f.path for f in state.files])

    def test_update_then_restore_previous_version(self):
        self.install_version("0.3.1", b"engine v1")
        state2, _ = self.install_version("0.3.2", b"engine v2", pdb=None)
        self.assertFalse((self.root / "scripts" / "gta_reversed.pdb").exists(), "stale pdb removed")
        self.assertEqual(self.installer.state().tag, "lw-engine-v0.3.2")
        restored = self.installer.restore(state2.backup_id)
        self.assertEqual(restored.tag, "lw-engine-v0.3.1")
        self.assertEqual((self.root / "scripts" / "gta_reversed.asi").read_bytes(), b"engine v1")
        self.assertEqual((self.root / "scripts" / "gta_reversed.pdb").read_bytes(), b"PDB")
        self.assertEqual(self.installer.verify(), [])

    def test_rollback_to_cached_version_without_network(self):
        self.install_version("0.3.1", b"engine v1")
        self.install_version("0.3.2", b"engine v2")
        self.assertEqual([m.tag for m in self.installer.cached_versions()], ["lw-engine-v0.3.2", "lw-engine-v0.3.1"])
        self.installer.install(self.installer.cached("lw-engine-v0.3.1"), reason="rollback")
        self.assertEqual((self.root / "scripts" / "gta_reversed.asi").read_bytes(), b"engine v1")

    def test_restore_first_backup_returns_to_vanilla(self):
        state, _ = self.install_version("0.3.1", b"engine v1")
        self.assertIsNone(self.installer.restore(state.backup_id))
        self.assertFalse((self.root / "scripts" / "gta_reversed.asi").exists())
        self.assertIsNone(self.installer.state())

    def test_uninstall_keeps_backup(self):
        self.install_version("0.3.1", b"engine v1")
        backup = self.installer.uninstall()
        self.assertFalse((self.root / "scripts" / "gta_reversed.asi").exists())
        self.installer.restore(backup)
        self.assertEqual((self.root / "scripts" / "gta_reversed.asi").read_bytes(), b"engine v1")

    def test_failed_install_rolls_back(self):
        old = self.root / "scripts" / "gta_reversed.asi"
        old.write_bytes(b"previous")
        out, manifest = make_release(self.tmp, "0.3.1", b"engine v1")
        files = self.tmp / "x"
        extract_verified(out / manifest.archive_name, manifest, files)
        self.installer.cache_version(manifest, files)
        real = install_mod._atomic_copy
        calls = {"n": 0}

        def flaky(src, dst):
            if "backups" not in str(dst) and "versions" not in str(dst):
                calls["n"] += 1
                if calls["n"] == 2:
                    raise OSError("disk full")
            return real(src, dst)

        with mock.patch.object(install_mod, "_atomic_copy", flaky), self.assertRaises(OSError):
            self.installer.install(manifest)
        self.assertEqual(old.read_bytes(), b"previous")
        self.assertFalse((self.root / "scripts" / "gta_reversed.pdb").exists())
        self.assertIsNone(self.installer.state())

    def test_refuses_while_game_runs_or_unvalidated(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine v1")
        files = self.tmp / "x"
        extract_verified(out / manifest.archive_name, manifest, files)
        busy = Installer(self.game, running_check=lambda: True)
        with self.assertRaises(InstallError):
            busy.install(manifest, files)
        import dataclasses
        unvalidated = dataclasses.replace(manifest, validation=dataclasses.replace(manifest.validation, ci=False))
        with self.assertRaises(InstallError):
            self.installer.install(unvalidated, files)

    def test_damaged_backup_is_not_restored(self):
        (self.root / "scripts" / "gta_reversed.asi").write_bytes(b"previous")
        state, _ = self.install_version("0.3.1", b"engine v1")
        saved = self.root / "LivingWorld" / "backups" / state.backup_id / "files" / "scripts" / "gta_reversed.asi"
        saved.write_bytes(b"corrupted")
        with self.assertRaises(InstallError):
            self.installer.restore(state.backup_id)
        self.assertEqual((self.root / "scripts" / "gta_reversed.asi").read_bytes(), b"engine v1")
        with self.assertRaises(InstallError):
            self.installer.restore("../../x")


class TrustAndProvenanceTests(Base):
    def test_exe_fingerprint_pinned_on_first_use(self):
        self.assertEqual(self.installer.check_exe_fingerprint(), "pinned")
        self.assertEqual(self.installer.check_exe_fingerprint(), "unchanged")
        (self.root / "gta_sa.exe").write_bytes(fake_pe(COMPACT, marker=b"patched"))
        with self.assertRaises(InstallError):
            self.installer.check_exe_fingerprint()
        self.assertEqual(self.installer.check_exe_fingerprint(accept_new=True), "pinned")
        self.assertEqual(self.installer.check_exe_fingerprint(), "unchanged")

    def test_attestation_policy(self):
        from lw_launcher.releases import verify_attestation
        ok = mock.Mock(return_value=mock.Mock(returncode=0, stdout="", stderr=""))
        bad = mock.Mock(return_value=mock.Mock(returncode=1, stdout="", stderr="no matching attestations"))
        self.assertEqual(verify_attestation(Path("a.zip"), "o/r", runner=ok)[0], "verified")
        self.assertEqual(ok.call_args.args[0], ["gh", "attestation", "verify", "a.zip", "--repo", "o/r"])
        self.assertEqual(verify_attestation(Path("a.zip"), "o/r", runner=bad)[0], "failed")
        # Seen for real: gh present but Sigstore/TUF unreachable. Not evidence against the file.
        infra = mock.Mock(return_value=mock.Mock(returncode=1, stdout="",
                          stderr="Error: error creating Sigstore verifier: no valid Sigstore verifiers could be initialized"))
        self.assertEqual(verify_attestation(Path("a.zip"), "o/r", runner=infra)[0], "unavailable")
        login = mock.Mock(return_value=mock.Mock(returncode=4, stdout="", stderr="To get started with GitHub CLI, please run: gh auth login"))
        self.assertEqual(verify_attestation(Path("a.zip"), "o/r", runner=login)[0], "unavailable")
        gh = FakeGitHub(self.tmp)
        gh.publish(*make_release(self.tmp, "0.3.1", b"engine"))
        client = ReleaseClient("samuelsa34-hub/gta-reversed", BRANCH, gh.fetch, gh.download)
        with self.assertRaises(ReleaseError):
            fetch_into_cache(client, self.installer, attest=lambda p: ("failed", "forged"))
        with self.assertRaises(ReleaseError):
            fetch_into_cache(client, self.installer, attest=lambda p: ("unavailable", "no gh"), require_attestation=True)
        m = fetch_into_cache(client, self.installer, attest=lambda p: ("unavailable", "no gh"))
        self.assertEqual(m.tag, "lw-engine-v0.3.1")
        seen = []
        fetch_into_cache(client, self.installer, attest=lambda p: (seen.append(p.name) or ("verified", "ok")))
        self.assertEqual(seen, [m.archive_name])


class ProcessStateTests(Base):
    def test_unknown_process_state_blocks_changes(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine v1")
        files = self.tmp / "x"
        extract_verified(out / manifest.archive_name, manifest, files)
        for state in ("unknown", "running"):
            with self.subTest(state=state), self.assertRaises(InstallError):
                Installer(self.game, running_check=lambda s=state: s).install(manifest, files)
        self.assertFalse((self.root / "scripts" / "gta_reversed.asi").exists())
        Installer(self.game, running_check=lambda: "stopped").install(manifest, files)

    def test_process_state_detection(self):
        from lw_launcher.game import game_process_state
        ok = lambda out, rc=0: mock.Mock(return_value=mock.Mock(returncode=rc, stdout=out))
        self.assertEqual(game_process_state(None, ok('"gta_sa.exe","1234"'), "win32"), "running")
        self.assertEqual(game_process_state(None, ok("INFO: No tasks"), "win32"), "stopped")
        self.assertEqual(game_process_state(None, ok("", rc=1), "win32"), "unknown")
        self.assertEqual(game_process_state(None, mock.Mock(side_effect=OSError("no tasklist")), "win32"), "unknown")
        self.assertEqual(game_process_state(None, ok("", rc=0), "linux"), "running")
        self.assertEqual(game_process_state(None, ok("", rc=1), "linux"), "stopped")
        self.assertEqual(game_process_state(None, ok("", rc=2), "linux"), "unknown")
        self.assertEqual(game_process_state(None, mock.Mock(side_effect=FileNotFoundError()), "linux"), "unknown")
        with mock.patch.object(game_mod, "_exe_locked", return_value=True):
            self.assertEqual(game_process_state(self.game, ok("INFO: No tasks"), "win32"), "running")
        with mock.patch.object(game_mod, "_exe_locked", return_value=None):
            self.assertEqual(game_process_state(self.game, ok("INFO: No tasks"), "win32"), "unknown")


class LivingWorldDataBackupTests(Base):
    def test_new_living_world_data_is_backed_up_and_restorable(self):
        lw = self.root / "LivingWorld"
        (lw / "saves").mkdir(parents=True)
        (lw / "legacy").mkdir()
        (lw / "saves" / "GTASAsf1.b.lw.json").write_text('{"v": 1}')
        (lw / "config.json").write_text('{"mode": "living_world"}')
        (lw / "legacy" / "DebugModules-living-world.json").write_text("{}")
        (lw / "session.json").write_text("{}")  # runtime scratch: not player data
        state, _ = self.install_version("0.3.1", b"engine v1")
        meta = json.loads((lw / "backups" / state.backup_id / "backup.json").read_text())
        names = sorted(i["name"] for i in meta["debug_state"])
        self.assertEqual(names, ["LivingWorld/config.json", "LivingWorld/legacy/DebugModules-living-world.json",
                                 "LivingWorld/saves/GTASAsf1.b.lw.json"])
        (lw / "saves" / "GTASAsf1.b.lw.json").write_text('{"v": 2}')
        self.installer.restore(state.backup_id)
        self.assertEqual((lw / "saves" / "GTASAsf1.b.lw.json").read_text(), '{"v": 2}', "not rolled back by default")
        state, _ = self.install_version("0.3.1", b"engine v1")
        self.installer.restore(self.installer.backups()[-1].id, include_debug_state=True)
        self.assertEqual((lw / "saves" / "GTASAsf1.b.lw.json").read_text(), '{"v": 1}')

    def test_living_world_data_paths_are_strict(self):
        from lw_launcher.install import _is_living_world_data as ok
        self.assertTrue(ok("LivingWorld/saves/GTASAsf1.b.lw.json"))
        self.assertTrue(ok("DebugModules.json"))
        for bad in ("LivingWorld/saves/../../gta_sa.exe", "LivingWorld/state.json", "LivingWorld/backups/x/backup.json",
                    "LivingWorld/saves/sub/x.json", "/LivingWorld/config.json", "LivingWorld\\config.json", "scripts/x.asi"):
            self.assertFalse(ok(bad), bad)


class RecoveryTests(Base):
    def test_interrupted_install_is_rolled_back_on_next_run(self):
        old = self.root / "scripts" / "gta_reversed.asi"
        old.write_bytes(b"previous")
        out, manifest = make_release(self.tmp, "0.3.1", b"engine v1")
        files = self.tmp / "x"
        extract_verified(out / manifest.archive_name, manifest, files)
        real = install_mod._atomic_copy
        calls = {"n": 0}

        def killed(src, dst):  # process killed while writing the 2nd engine file
            if "backups" not in str(dst):
                calls["n"] += 1
                if calls["n"] == 2:
                    raise SystemExit("power cut")
            return real(src, dst)

        with mock.patch.object(install_mod, "_atomic_copy", killed), self.assertRaises(SystemExit):
            self.installer.install(manifest, files)
        self.assertEqual(old.read_bytes(), b"engine v1", "half-installed state left behind")
        (self.root / "scripts" / "gta_reversed.pdb.lwtmp").write_bytes(b"partial")
        fresh = Installer(self.game, running_check=lambda: False)
        self.assertEqual(fresh.pending()["op"], "install")
        self.assertIsNotNone(fresh.recover())
        self.assertEqual(old.read_bytes(), b"previous")
        self.assertFalse((self.root / "scripts" / "gta_reversed.pdb").exists())
        self.assertFalse((self.root / "scripts" / "gta_reversed.pdb.lwtmp").exists())
        self.assertIsNone(fresh.pending())
        self.assertIsNone(fresh.state())

    def test_half_written_backup_folder_is_removed(self):
        orphan = self.root / "LivingWorld" / "backups" / "20260101-000000"
        (orphan / "files").mkdir(parents=True)
        self.installer.recover()
        self.assertFalse(orphan.exists())

    def test_interrupted_restore_is_completed(self):
        self.install_version("0.3.1", b"engine v1")
        state2, _ = self.install_version("0.3.2", b"engine v2")
        self.installer._begin("restore", state2.backup_id)  # crash right after journaling
        self.assertEqual(self.installer.recover(), state2.backup_id)
        self.assertEqual((self.root / "scripts" / "gta_reversed.asi").read_bytes(), b"engine v1")
        self.assertEqual(self.installer.state().tag, "lw-engine-v0.3.1")

    def test_living_world_data_is_backed_up_but_not_rolled_back_by_default(self):
        data = self.root / "DebugModules.json"
        data.write_text('{"house": 1}')
        state, _ = self.install_version("0.3.1", b"engine v1")
        data.write_text('{"house": 2}')  # player progress after the install
        self.installer.restore(state.backup_id)
        self.assertEqual(data.read_text(), '{"house": 2}')
        state, _ = self.install_version("0.3.1", b"engine v1")
        self.installer.restore(state.backup_id, include_debug_state=True)
        self.assertEqual(data.read_text(), '{"house": 2}')
        first = self.installer.backups()[-1].id
        self.installer.restore(first, include_debug_state=True)
        self.assertEqual(data.read_text(), '{"house": 1}')


class FakeGitHub:
    def __init__(self, tmp: Path):
        self.tmp, self.releases, self.blobs = tmp, [], {}

    def publish(self, out: Path, manifest, draft=False):
        assets = []
        for f in out.iterdir():
            url = f"https://example.test/{manifest.tag}/{f.name}"
            self.blobs[url] = f
            assets.append({"name": f.name, "browser_download_url": url})
        self.releases.append({"tag_name": manifest.tag, "name": manifest.tag, "draft": draft,
                              "prerelease": True, "assets": assets})

    def fetch(self, url, max_bytes):
        if "/releases?" in url:
            return json.dumps(self.releases).encode()
        return self.blobs[url].read_bytes()

    def download(self, url, dest, max_bytes):
        shutil.copyfile(self.blobs[url], dest)


class ReleaseTests(Base):
    def setUp(self):
        super().setUp()
        self.gh = FakeGitHub(self.tmp)
        self.client = ReleaseClient("samuelsa34-hub/gta-reversed", BRANCH, self.gh.fetch, self.gh.download)

    def test_latest_validated_release_is_downloaded_and_installed(self):
        for v, p in (("0.3.2", b"v2"), ("0.3.10", b"v10"), ("0.3.3", b"v3")):
            self.gh.publish(*make_release(self.tmp, v, p))
        other_out, other = make_release(self.tmp / "o", "0.4.0", b"other", branch="feature/x")
        self.gh.publish(other_out, other)
        draft_out, draft = make_release(self.tmp / "d", "0.5.0", b"draft")
        self.gh.publish(draft_out, draft, draft=True)
        manifest = fetch_into_cache(self.client, self.installer, attest=lambda p: ("unavailable", "test"))
        self.assertEqual(manifest.tag, "lw-engine-v0.3.10")
        self.installer.install(manifest)
        self.assertEqual((self.root / "scripts" / "gta_reversed.asi").read_bytes(), b"v10")

    def test_tampered_archive_is_rejected(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine")
        (out / manifest.archive_name).write_bytes(b"not the archive")
        self.gh.publish(out, manifest)
        release, m = self.client.latest()
        with self.assertRaises(ReleaseError):
            self.client.download(release, m, self.tmp / "dl")

    def test_sums_mismatch_is_rejected(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine")
        (out / SUMS_ASSET).write_text(f"{'0' * 64}  {manifest.archive_name}\n")
        self.gh.publish(out, manifest)
        release, m = self.client.latest()
        with self.assertRaises(ReleaseError):
            self.client.download(release, m, self.tmp / "dl")

    def test_zip_slip_and_extra_files_rejected(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine")
        for evil in ("../../gta_sa.exe", "scripts/extra.asi"):
            bad = self.tmp / "bad.zip"
            shutil.copy(out / manifest.archive_name, bad)
            with zipfile.ZipFile(bad, "a") as zf:
                zf.writestr(evil, b"x")
            with self.subTest(evil=evil), self.assertRaises(ReleaseError):
                extract_verified(bad, manifest, self.tmp / "ex")

    def test_no_release_available(self):
        with self.assertRaises(ReleaseError):
            self.client.latest()


class GameAndCliTests(Base):
    def test_open_game_variants(self):
        self.assertEqual(open_game(self.root / "gta_sa.exe").root, self.game.root)
        with self.assertRaises(GameError):
            open_game(self.tmp)
        with self.assertRaises(GameError):
            open_game(self.root / "models" / "gta3.img")

    def test_asi_loader_detection(self):
        self.assertEqual(self.game.asi_loaders(), [])
        (self.root / "vorbisFile.dll").write_bytes(b"game library")
        self.assertEqual(self.game.asi_loaders(), [], "plain vorbisFile.dll is the game's own")
        (self.root / "dinput8.dll").write_bytes(fake_pe(4096))  # e.g. the mouse fix from plugins.zip
        report = self.game.loader_report()
        self.assertEqual((report.loaders, report.unidentified), ((), ("dinput8.dll",)))
        self.assertTrue(any("mouse fix" in n for n in report.notes))
        (self.root / "dinput8.dll").write_bytes(fake_pe(4096, marker=b"Ultimate ASI Loader v7"))
        (self.root / "vorbisHooked.dll").write_bytes(b"x")
        self.assertEqual(len(self.game.asi_loaders()), 2)
        (self.root / "dinput8.dll").write_bytes(fake_pe(4096, machine=0x8664, marker=b"Ultimate ASI Loader"))
        self.assertNotIn("dinput8.dll", self.game.asi_loaders(), "a 64-bit DLL cannot load in gta_sa.exe")
        (self.root / "dinput8.dll").write_bytes(fake_pe(4096, characteristics=0x0102, marker=b"Ultimate ASI Loader"))
        self.assertNotIn("dinput8.dll", self.game.asi_loaders(), "an .exe renamed to a DLL is not a loader")
        (self.root / "dinput8.dll").write_bytes(fake_pe(4096, characteristics=0x2102, marker=b"Ultimate ASI Loader"))
        self.assertIn("dinput8.dll", self.game.asi_loaders())

    def test_exe_compatibility(self):
        from lw_launcher.game import check_exe
        self.assertTrue(self.game.exe_check().compatible)
        exe = self.root / "gta_sa.exe"
        exe.write_bytes(fake_pe(COMPACT, characteristics=0x0102, magic=0x10B, subsystem=2))
        self.assertTrue(check_exe(exe).compatible)
        self.assertIn("not an authentication", check_exe(exe).describe())
        for data, why in ((fake_pe(14_383_616), "size"), (fake_pe(COMPACT, machine=0x8664), "x86"),
                          (b"\0" * COMPACT, "PE header"),
                          (fake_pe(COMPACT, characteristics=0x2102, magic=0x10B, subsystem=2), "DLL"),
                          (fake_pe(COMPACT, characteristics=0x0102, magic=0x20B, subsystem=2), "PE32"),
                          (fake_pe(COMPACT, characteristics=0x0102, magic=0x10B, subsystem=3), "GUI")):
            exe.write_bytes(data)
            result = check_exe(exe)
            with self.subTest(why=why):
                self.assertFalse(result.compatible)
                self.assertIn(why, result.describe())

    def test_incompatible_exe_blocks_install_and_launch_unless_overridden(self):
        (self.root / "gta_sa.exe").write_bytes(fake_pe(14_383_616))
        out, manifest = make_release(self.tmp, "0.3.1", b"engine v1")
        files = self.tmp / "x"
        extract_verified(out / manifest.archive_name, manifest, files)
        with self.assertRaises(InstallError):
            self.installer.install(manifest, files)
        self.assertFalse((self.root / "scripts" / "gta_reversed.asi").exists())
        with self.assertRaises(GameError):
            launch(self.game, popen=mock.Mock())
        forced = Installer(self.game, running_check=lambda: False, allow_incompatible_exe=True)
        forced.install(manifest, files)
        with mock.patch.object(game_mod, "game_process_state", return_value="stopped"):
            launch(self.game, popen=mock.Mock(), allow_incompatible=True)

    def test_other_plugins_listed(self):
        (self.root / "scripts" / "gta_reversed.asi").write_bytes(b"x")
        (self.root / "scripts" / "SilentPatchSA.asi").write_bytes(b"x")
        (self.root / "modloader.asi").write_bytes(b"x")
        self.assertEqual(self.game.other_plugins(), ["scripts/SilentPatchSA.asi", "modloader.asi"])

    def test_session_confirmation_needs_our_nonce_and_pid(self):
        from lw_launcher.game import wait_for_session

        class Proc:
            def __init__(self, pid, alive=True):
                self.pid, self.alive, self.returncode = pid, alive, None
            def poll(self):
                return None if self.alive else 1

        session = self.root / "LivingWorld" / "session.json"
        session.parent.mkdir(exist_ok=True)
        clock = iter(range(0, 1000))
        fast = dict(timeout=3, sleep=lambda s: None, clock=lambda: next(clock))
        session.write_text(json.dumps({"nonce": "old-run", "pid": 42, "mode": "living_world"}))
        self.assertFalse(wait_for_session(self.game, Proc(42), "abc", **fast).confirmed, "stale file from a previous run")
        session.write_text(json.dumps({"nonce": "abc", "pid": 7}))
        r = wait_for_session(self.game, Proc(42), "abc", **fast)
        self.assertFalse(r.confirmed)
        self.assertIn("another process", r.reason)
        session.write_text(json.dumps({"nonce": "abc", "pid": 42, "mode": "original", "safe_mode": "requested"}))
        r = wait_for_session(self.game, Proc(42), "abc", **fast)
        self.assertTrue(r.confirmed)
        self.assertIn("original", r.reason)
        r = wait_for_session(self.game, Proc(42, alive=False), "abc", **fast)
        self.assertFalse(r.confirmed)
        self.assertIn("exited", r.reason)

    def test_cli_install_local_status_verify(self):
        out, manifest = make_release(self.tmp, "0.3.1", b"engine")
        folder = self.tmp / "local"
        extract_verified(out / manifest.archive_name, manifest, folder / "files")
        shutil.copy(out / MANIFEST_ASSET, folder / MANIFEST_ASSET)
        env = {"APPDATA": str(self.tmp / "appdata")}
        with mock.patch.dict("os.environ", env), mock.patch.object(install_mod, "game_process_state", return_value="stopped"):
            buf = io.StringIO()
            self.assertEqual(cli.main(["--game", str(self.root), "install-local", str(folder)], out=buf), 0)
            self.assertIn("Not an in-game validation".lower(), buf.getvalue().lower())
            buf = io.StringIO()
            self.assertEqual(cli.main(["status"], out=buf), 0)  # game folder remembered
            self.assertIn("lw-engine-v0.3.1", buf.getvalue())
            self.assertIn("ASI loader: none found", buf.getvalue())
            self.assertEqual(cli.main(["verify"], out=io.StringIO()), 0)
            (self.root / "scripts" / "gta_reversed.asi").write_bytes(b"x")
            self.assertEqual(cli.main(["verify"], out=io.StringIO()), 1)
            buf = io.StringIO()
            self.assertEqual(cli.main(["launch"], out=buf), 1)
            self.assertIn("Refusing to launch", buf.getvalue())
            self.assertEqual(cli.main(["restore"], out=io.StringIO()), 0)
            self.assertFalse((self.root / "scripts" / "gta_reversed.asi").exists())


class ZipappTests(unittest.TestCase):
    def test_zipapp_runs(self):
        import subprocess
        sys.path.insert(0, str(HERE.parent))
        import build_zipapp
        with tempfile.TemporaryDirectory() as tmp:
            pyz = build_zipapp.build(Path(tmp) / "l.pyz")
            out = subprocess.run([sys.executable, str(pyz), "--version"], capture_output=True, text=True, check=True)
            self.assertIn("lw_launcher", out.stdout)
            names = zipfile.ZipFile(pyz).namelist()
            self.assertIn("lw_launcher/install.py", names)
            self.assertFalse(any(n.startswith("tests/") for n in names))


if __name__ == "__main__":
    unittest.main()
