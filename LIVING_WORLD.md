# San Andreas: Living World

**Experimental source-code project on the GTA Reversed fork. Not a complete or verified playable mod.**

Development branch: `living-world/engine-v0.2`
Review against master: [Living World PR #1](https://github.com/samuelsa34-hub/gta-reversed/pull/1)

## What is actually in the repository

- Engine fixes: safer route-point indexing, car follow reference cleanup and distance limits.
- Experimental F7 **Living World - Convoy**: register up to five vehicles, assign an existing recruited group follower to a parked automobile, request CJ to board as passenger, use a map waypoint, drive, regroup, hold and monitor arrival/interruption. Recovery of distant/lost escorts is experimental.
- F7 **Living World - Garage**: vehicle metadata records, unique IDs/plates, garage assignments, parking location flags, and fictional trunk item manifests, saved in the tools' JSON state. This is **not** physical vehicle persistence in GTA save files. Malformed module records are preserved in read-only recovery mode.
- F7 **Living World - Home & Life**: property/room design records, desired gang day/night routines, and device-use/training statistics. These are stored plans, not 3D interiors or autonomous NPC behavior. A separate command requests GTA's existing group gather task.
- Portable C++ unit tests, GitHub Actions checks, and per-step engineering notes.

## What is not playable yet

No new walkable villa/castle interiors, interactive furniture, phone/tablet apps, physical vehicle garage restore, actual trunk contents transferred from CJ's inventory, NPC house parties, full gang scheduling, fitness body morphs, modern aircraft/cars, police investigations, family simulation, or complete mission pack have been implemented.

## Tests

```sh
cmake -S tests/living_world -B build/lw-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/lw-tests --parallel
ctest --test-dir build/lw-tests --output-on-failure
```

These tests use mocks. The **full GTA Reversed Windows/MSVC build and in-game validation are mandatory** before calling this playable. The branch is experimental and must remain separate from `master` until the release gates pass.

More detail: [release status](docs/LIVING_WORLD_RELEASE_STATUS.md), [roadmap](docs/LIVING_WORLD_ROADMAP.md), [integration](docs/LIVING_WORLD_INTEGRATION.md).

## Launcher

Install, update, back up, restore and start the engine with the Living World Launcher: see [docs/LIVING_WORLD_LAUNCHER.md](docs/LIVING_WORLD_LAUNCHER.md).

## Audit

Stability, compatibility and non-regression audit of v0.3: [docs/LIVING_WORLD_AUDIT_V03.md](docs/LIVING_WORLD_AUDIT_V03.md).
