# Living World Launcher

The launcher installs, updates, backs up, restores and starts the Living World
engine (`gta_reversed.asi`) in your own GTA San Andreas installation. It downloads
only builds that passed CI on GitHub, checks every byte against a manifest, and
backs up every file before it replaces it.

> A build offered by the launcher has **compiled and passed the automated checks**.
> That is **not an in-game validation**. Every release is published as a prerelease
> and says so.

## What you need

- Your own GTA San Andreas installation with the **Compact** `gta_sa.exe`
  (exactly 5,189,632 bytes, 32-bit x86), as GTA Reversed requires. The launcher
  refuses to install or launch with any other executable unless you pass
  `--allow-incompatible-exe` (expect crashes). The launcher never ships, copies or
  patches game files.
- An ASI loader in the game folder, for example
  [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases)
  (`dinput8.dll`) or Silent's ASI Loader (`vorbisFile.dll` + `vorbisHooked.dll`).
  The launcher identifies a loader by its content and architecture, not its file name
  (the `dinput8.dll` in `contrib/plugins.zip` is a mouse fix, not a loader). It warns if
  none is found but never installs one. A proxy DLL counts only if it is an x86 DLL
  image carrying an ASI-loader signature.
- Python 3.10 or later (Windows to launch the game; any OS to manage files).

## Use

Download `living-world-launcher.pyz` from a `lw-engine-v*` release, then:

```
python living-world-launcher.pyz                         # window
python living-world-launcher.pyz --game "C:\Games\GTA San Andreas" status
python living-world-launcher.pyz update                  # latest validated build (game folder remembered)
python living-world-launcher.pyz releases                # list validated releases
python living-world-launcher.pyz install lw-engine-v0.3.12
python living-world-launcher.pyz cached                  # versions kept locally for rollback
python living-world-launcher.pyz verify
python living-world-launcher.pyz backups
python living-world-launcher.pyz restore [<backup id>]   # default: latest backup
python living-world-launcher.pyz uninstall               # a backup is kept
python living-world-launcher.pyz launch [-- game args]   # verifies files, then confirms the session
python living-world-launcher.pyz launch --safe-mode      # every Living World module off for this run
python living-world-launcher.pyz launch --mode original  # or living_world / experimental
```

From a checkout: `python -m lw_launcher ...` inside `tools/launcher`.
`LW_GITHUB_TOKEN` can be set to raise the GitHub API rate limit; it is only sent to
`api.github.com`.

## Session confirmation and safe mode

`launch` generates a random nonce and passes it to the game (`LW_SESSION_NONCE`),
together with `LW_SAFE_MODE=1` for `--safe-mode` and `LW_MODE` for `--mode`. The
engine's Living World runtime writes `LivingWorld/session.json` with that nonce, its
process id, the effective mode and modules. The launcher reports success only if the
file carries **this** nonce and **this** child's pid while the process is still
running; a stale file from an earlier run, another process or an early exit is reported
as a failure.

Safe mode starts the engine with no Living World module and the reference native
behaviour. The engine also enters safe mode by itself if the previous start never
reached a playable game and did not shut down cleanly (can be turned off in the
Runtime window).

### Session stages

`session.json` carries a `stage`, written by the engine as it changes:
`engine_initialised` (main menu, no world), `world_loading`, `world_loaded`, then
`session_playable` (the player controls the game). The launcher's confirmation proves
the engine started in this process; the stage it prints says how far the session got.
It never claims a session is playable from the engine start alone.

## Executable and provenance

The size and PE checks (PE32, x86, executable GUI image, 5,189,632 bytes) only screen
the layout of the Compact exe; **they are not an authentication**. The first exe that
passes is pinned by SHA-256 (`LivingWorld/trusted_exe.json`). A later change is refused
until you confirm with `--accept-new-exe`.

Downloads are checked against the manifest and `SHA256SUMS`. When the GitHub CLI is
installed and signed in, the archive's build-provenance attestation is verified too
(`gh attestation verify`). A failed attestation always aborts; a missing `gh` only
aborts with `--require-attestation`.

## What the launcher changes

Only files directly in `scripts/` with the extensions `.asi`, `.pdb` or `.ini`, as
listed in the release manifest. Anything else (gta_sa.exe, `models/`, `data/`,
`audio/`, archives) is refused by the manifest validator before any download is
unpacked.

Its own data lives in `<game>/LivingWorld/`:

| Path | Content |
|---|---|
| `state.json` | installed version, commit, files the launcher wrote and their SHA-256 |
| `backups/<id>/` | the files an operation replaced, plus `backup.json` (what existed, hashes, previous state) |
| `versions/<tag>/` | verified copies of downloaded versions, for rollback without network |

- **Install / update**: back up every file to be replaced (or record that it didn't
  exist), write each new file atomically, verify the result. Any failure restores the
  backup automatically.
- **`gta-reversed.ini`** is installed only if you have none; your settings are never
  overwritten.
- **Restore** checks the backup's own hashes first, then puts files and launcher
  state back exactly as they were. Restoring the first backup returns the folder to
  its pre-launcher state.
- Each backup also keeps a copy of your Living World data: `DebugModules.json`,
  `LivingWorld/config.json`, the per-save files `LivingWorld/saves/*.json` (and any
  `*.kept` file set aside from another format) and `LivingWorld/legacy/*.json`. They
  are put back only with `restore --include-debug-state`, so rolling back engine files
  never erases your progress by surprise. Launcher files (`state.json`, `backups/`,
  `versions/`) and runtime scratch (`session.json`, `start.marker`) are not copied.
- Every change is journaled in `LivingWorld/transaction.json`. If the launcher is
  killed or the PC loses power mid-way, the next run rolls the change back (or finishes
  a restore) from its backup before doing anything else; `status` reports it.
- Up to 20 backups are kept. Install, update, restore and launch are refused while
  `gta_sa.exe` is running, **and also when the launcher cannot tell** (process list
  unavailable, or on Windows the executable cannot be opened to check its lock). In
  that case nothing is changed; close the game, check permissions, and try again.

## Integrity chain

1. `living-world-release.yml` runs on each push to `living-world/engine-v0.2`.
2. `tools/launcher/ci_gate.py` waits until **Build** (Windows x86 Debug/Release ×
   Unity/NoUnity) and **Static Analysis** succeeded on that exact commit (and the Living
   World portable checks when they ran). Any failure or cancellation publishes
   nothing.
3. The Release-Unity artifact of that very Build run is downloaded, not rebuilt.
4. `package_release.py` writes a reproducible archive (fixed timestamps), the manifest
   (files, sizes, SHA-256, commit, branch, checks, link to the Build run,
   `in_game: false`) and `SHA256SUMS`, then re-verifies everything the way the launcher
   will.
5. Build provenance is attested (`gh attestation verify <file> -R samuelsa34-hub/gta-reversed`).
6. The release is published as a prerelease tagged `lw-engine-v0.3.<run>`.

The launcher accepts a release only when the manifest is valid, says CI passed, was
built from `living-world/engine-v0.2`, and when the archive hash matches both the
manifest and `SHA256SUMS`. The archive must contain exactly the manifest's files with
the listed sizes and hashes. Zip paths escaping `scripts/` are rejected.

## Tests

```
python -m unittest discover -s tools/launcher/tests -v
```

39 tests cover session confirmation (nonce, pid, early exit), safe mode and mode
passing, executable screening and fingerprint pinning, attestation policy,
executable compatibility, ASI loader identification, interrupted
operations, manifest validation, unsafe paths, reproducible packaging, tampering,
install/backup/restore/rollback, automatic rollback on failure, preserved config,
damaged backups, release selection and download checks, the CI gate, the CLI and
the launch command. The `Living World launcher` workflow runs them on Ubuntu and
Windows with Python 3.10 and 3.12.

## Not covered yet

- Starting the game is tested with a stub process. A real launch has not been
  validated in game.
- No signed Windows executable. The launcher is a Python zipapp.
