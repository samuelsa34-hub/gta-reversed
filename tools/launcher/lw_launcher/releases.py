"""Finding and downloading CI-validated Living World releases from GitHub.

A release is usable only if:
  * its tag starts with ``lw-engine-v`` and it carries the manifest, the archive
    and SHA256SUMS assets;
  * the manifest is valid, says CI validation passed, and was built from the
    expected branch;
  * the archive's SHA-256 matches both the manifest and SHA256SUMS;
  * the archive contains exactly the files of the manifest, each with the
    listed size and SHA-256.
Anything else is rejected before a single byte reaches the game folder.
"""
from __future__ import annotations

import json
import os
import shutil
import tempfile
import urllib.error
import urllib.request
import zipfile
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from typing import Callable

from .manifest import (MANIFEST_ASSET, SUMS_ASSET, TAG_PREFIX, Manifest, ManifestError, load_manifest,
                       parse_sums, safe_relative_path, sha256_file, sha256_bytes, verify_tree)

DEFAULT_REPO = "samuelsa34-hub/gta-reversed"
DEFAULT_BRANCH = "living-world/engine-v0.2"
API = "https://api.github.com"
MAX_ARCHIVE = 512 * 1024 * 1024
MAX_SMALL_ASSET = 1024 * 1024

Fetcher = Callable[[str, int], bytes]          # (url, max_bytes) -> body
Downloader = Callable[[str, Path, int], None]  # (url, destination, max_bytes)


class ReleaseError(RuntimeError):
    pass


def _headers(accept: str, url: str) -> dict[str, str]:
    headers = {"Accept": accept, "User-Agent": "living-world-launcher", "X-GitHub-Api-Version": "2022-11-28"}
    token = os.environ.get("LW_GITHUB_TOKEN")
    # Optional token (higher rate limit); only ever sent to the GitHub API host.
    if token and url.startswith(API + "/"):
        headers["Authorization"] = f"Bearer {token}"
    return headers


def http_fetch(url: str, max_bytes: int) -> bytes:
    if not url.startswith("https://"):
        raise ReleaseError(f"refusing non-HTTPS URL {url}")
    api_listing = url.startswith(API) and "/releases/assets/" not in url
    accept = "application/vnd.github+json" if api_listing else "application/octet-stream"
    request = urllib.request.Request(url, headers=_headers(accept, url))
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            body = response.read(max_bytes + 1)
    except urllib.error.URLError as exc:
        raise ReleaseError(f"download failed: {url}: {exc}") from exc
    if len(body) > max_bytes:
        raise ReleaseError(f"response too large: {url}")
    return body


def http_download(url: str, destination: Path, max_bytes: int) -> None:
    if not url.startswith("https://"):
        raise ReleaseError(f"refusing non-HTTPS URL {url}")
    request = urllib.request.Request(url, headers=_headers("application/octet-stream", url))
    total = 0
    try:
        with urllib.request.urlopen(request, timeout=120) as response, open(destination, "wb") as out:
            while block := response.read(1 << 20):
                total += len(block)
                if total > max_bytes:
                    raise ReleaseError(f"download too large: {url}")
                out.write(block)
    except urllib.error.URLError as exc:
        raise ReleaseError(f"download failed: {url}: {exc}") from exc


@dataclass(frozen=True)
class RemoteRelease:
    tag: str
    name: str
    prerelease: bool
    published_at: str
    manifest_url: str
    archive_name: str
    archive_url: str
    sums_url: str


class ReleaseClient:
    def __init__(self, repo: str = DEFAULT_REPO, branch: str = DEFAULT_BRANCH,
                 fetch: Fetcher = http_fetch, download: Downloader = http_download):
        if repo.count("/") != 1:
            raise ReleaseError(f"invalid repository {repo!r}")
        self.repo, self.branch = repo, branch
        self._fetch, self._download = fetch, download

    def list_releases(self) -> list[RemoteRelease]:
        body = self._fetch(f"{API}/repos/{self.repo}/releases?per_page=50", 8 * MAX_SMALL_ASSET)
        try:
            items = json.loads(body)
        except json.JSONDecodeError as exc:
            raise ReleaseError("GitHub returned invalid JSON") from exc
        result = []
        for item in items if isinstance(items, list) else []:
            tag = item.get("tag_name", "")
            if not isinstance(tag, str) or not tag.startswith(TAG_PREFIX) or item.get("draft"):
                continue
            assets = {a.get("name"): a for a in item.get("assets", []) if isinstance(a, dict)}
            archives = [n for n in assets if isinstance(n, str) and n.endswith(".zip")]
            if MANIFEST_ASSET not in assets or SUMS_ASSET not in assets or len(archives) != 1:
                continue
            asset_url = lambda n: assets[n].get("browser_download_url") or assets[n].get("url", "")
            result.append(RemoteRelease(tag, str(item.get("name", tag)), bool(item.get("prerelease")),
                                        str(item.get("published_at", "")), asset_url(MANIFEST_ASSET),
                                        archives[0], asset_url(archives[0]), asset_url(SUMS_ASSET)))
        return result

    def manifest(self, release: RemoteRelease) -> Manifest:
        manifest = load_manifest(self._fetch(release.manifest_url, MAX_SMALL_ASSET))
        if manifest.tag != release.tag:
            raise ReleaseError(f"manifest tag {manifest.tag} does not match release {release.tag}")
        if manifest.branch != self.branch:
            raise ReleaseError(f"{release.tag} was built from {manifest.branch}, expected {self.branch}")
        if not manifest.validation.ci:
            raise ReleaseError(f"{release.tag} has not passed CI validation")
        if manifest.archive_name != release.archive_name or not manifest.archive_sha256:
            raise ReleaseError(f"{release.tag}: manifest does not describe archive {release.archive_name}")
        return manifest

    def validated(self) -> list[tuple[RemoteRelease, Manifest]]:
        """Every release that passes manifest checks, newest version first."""
        good = []
        for release in self.list_releases():
            try:
                good.append((release, self.manifest(release)))
            except (ReleaseError, ManifestError):
                continue
        return sorted(good, key=lambda pair: pair[1].version_key, reverse=True)

    def latest(self) -> tuple[RemoteRelease, Manifest]:
        found = self.validated()
        if not found:
            raise ReleaseError("no CI-validated Living World release is available")
        return found[0]

    def find(self, tag: str) -> tuple[RemoteRelease, Manifest]:
        for release, manifest in self.validated():
            if release.tag == tag:
                return release, manifest
        raise ReleaseError(f"validated release {tag} not found")

    def download(self, release: RemoteRelease, manifest: Manifest, workdir: Path) -> Path:
        """Download, verify and unpack a release. Returns the folder holding its files."""
        sums = parse_sums(self._fetch(release.sums_url, MAX_SMALL_ASSET).decode("utf-8"))
        if sums.get(release.archive_name) != manifest.archive_sha256:
            raise ReleaseError("SHA256SUMS and manifest disagree on the archive hash")
        manifest_bytes = self._fetch(release.manifest_url, MAX_SMALL_ASSET)
        if MANIFEST_ASSET in sums and sums[MANIFEST_ASSET] != sha256_bytes(manifest_bytes):
            raise ReleaseError("manifest does not match SHA256SUMS")
        workdir.mkdir(parents=True, exist_ok=True)
        archive = workdir / release.archive_name
        self._download(release.archive_url, archive, MAX_ARCHIVE)
        if manifest.archive_size and archive.stat().st_size != manifest.archive_size:
            raise ReleaseError("archive size does not match the manifest")
        if sha256_file(archive) != manifest.archive_sha256:
            raise ReleaseError("archive SHA-256 does not match the manifest")
        out = workdir / "files"
        extract_verified(archive, manifest, out)
        return out


def extract_verified(archive: Path, manifest: Manifest, destination: Path) -> None:
    """Unpack only the manifest's files, refusing extra, missing or unsafe entries."""
    expected = {entry.path.lower(): entry for entry in manifest.files}
    shutil.rmtree(destination, ignore_errors=True)
    destination.mkdir(parents=True)
    try:
        with zipfile.ZipFile(archive) as zf:
            names = [i for i in zf.infolist() if not i.is_dir()]
            seen = set()
            for info in names:
                rel = safe_relative_path(info.filename)
                key = str(rel).lower()
                entry = expected.get(key)
                if entry is None:
                    raise ReleaseError(f"archive contains unexpected file {info.filename}")
                if key in seen:
                    raise ReleaseError(f"archive lists {info.filename} twice")
                seen.add(key)
                if info.file_size != entry.size:
                    raise ReleaseError(f"archive size mismatch for {info.filename}")
                target = destination.joinpath(*PurePosixPath(entry.path).parts)
                target.parent.mkdir(parents=True, exist_ok=True)
                with zf.open(info) as src, open(target, "wb") as dst:
                    shutil.copyfileobj(src, dst, 1 << 20)
            missing = set(expected) - seen
            if missing:
                raise ReleaseError("archive is missing: " + ", ".join(sorted(missing)))
    except (zipfile.BadZipFile, ManifestError) as exc:
        raise ReleaseError(f"invalid archive: {exc}") from exc
    problems = verify_tree(manifest, destination)
    if problems:
        raise ReleaseError("archive content failed verification: " + "; ".join(problems))


def verify_attestation(path: Path, repo: str, runner=None) -> tuple[str, str]:
    """GitHub build-provenance attestation of a downloaded file, via the GitHub CLI.
    Returns ("verified" | "failed" | "unavailable", detail)."""
    import shutil as _shutil
    import subprocess
    if runner is None:
        if not _shutil.which("gh"):
            return "unavailable", "GitHub CLI (gh) not installed: provenance not checked"
        runner = subprocess.run
    try:
        result = runner(["gh", "attestation", "verify", str(path), "--repo", repo],
                        capture_output=True, text=True, timeout=120, check=False)
    except (OSError, subprocess.SubprocessError) as exc:
        return "unavailable", f"gh attestation could not run: {exc}"
    if result.returncode == 0:
        return "verified", "GitHub attestation verified for " + path.name
    detail = (result.stderr or result.stdout or "").strip().splitlines()
    text = detail[-1] if detail else f"exit code {result.returncode}"
    lowered = " ".join(detail).lower()
    # The check could not be carried out (no sign-in, no network to Sigstore/TUF, rate
    # limit...): that says nothing about the file, so it is "unavailable", not "failed".
    infrastructure = ("auth", "login", "sigstore verifier", "tuf", "dial tcp", "no such host",
                      "connection", "timeout", "timed out", "rate limit", "proxy", "tls", "certificate")
    if any(marker in lowered for marker in infrastructure):
        return "unavailable", f"attestation could not be checked: {text}"
    return "failed", text


def fetch_into_cache(client: ReleaseClient, installer, tag: str | None = None,
                     attest=None, require_attestation: bool = False, log=lambda m: None) -> Manifest:
    """Download a validated release (latest when tag is None) into the installer's cache.
    The archive's GitHub attestation is checked when possible; a failed attestation is
    always fatal, a missing tool only when require_attestation is set."""
    release, manifest = client.find(tag) if tag else client.latest()
    with tempfile.TemporaryDirectory(prefix="lw-launcher-") as tmp:
        files = client.download(release, manifest, Path(tmp))
        status, detail = (attest or (lambda p: verify_attestation(p, client.repo)))(Path(tmp) / release.archive_name)
        log(f"Provenance: {detail}")
        if status == "failed" or (status != "verified" and require_attestation):
            raise ReleaseError(f"provenance check failed for {release.tag}: {detail}")
        installer.cache_version(manifest, files)
    return manifest
