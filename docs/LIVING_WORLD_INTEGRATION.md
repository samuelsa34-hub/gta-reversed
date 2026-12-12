# Living World — integration and testing

**Development branch:** `living-world/engine-v0.2`. This is a Windows GTA Reversed extension experiment, not a released playable game build.

## Source layout
- `source/extensions/LivingWorld/`: game-facing convoy/chauffeur adapters plus portable business logic for convoy, garages, property plans, gang routines and lifestyle metadata.
- `source/toolsmenu/DebugModules/`: F7 developer windows (Convoy, Garage, Home & Life).
- `source/game_sa/CarAI.cpp` and `source/game_sa/Tasks/TaskTypes/TaskComplexDrivePointRoute.cpp`: safety patches.
- `tests/living_world/`: CMake portable C++20 tests using mocks (not the GTA engine).
- `docs/LIVING_WORLD_STEP_*.md`: detailed engineering notes for each step.

## Build and test

```sh
cmake -S tests/living_world -B build/lw-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/lw-tests --parallel
ctest --test-dir build/lw-tests --output-on-failure
```

The root `source/CMakeLists.txt` uses recursive source-file globbing on C++ files. The **real** engine must be built with the upstream-supported Windows/MSVC toolchain and external dependencies. Portable mock tests do not compile the whole game.

## Developer menus (if the Windows build and in-game launch succeed)
- **F7 > Tools > Living World - Convoy**: register NPC-driven cars; request CJ's passenger task; assign an already-recruited follower to drive an empty parked car; waypoint, dispatch, regroup, hold, clear, trip state and escort recovery.
- **F7 > Tools > Living World - Garage**: register vehicle metadata, garage names, approximate parking coordinates, fictional trunk inventory. Records are saved in `DebugModules.json`.
- **F7 > Tools > Living World - Home & Life**: property/room metadata, planned gang day/night activity and device/gym tracking. The group-gather action invokes an existing native GTA task.

Do not run experimental control commands during scripted missions or important saved games. Back up `DebugModules.json` before testing. A malformed garage module enters a read-only preservation state; the whole-file writer still needs separate hardening.

## Not yet connected to the game world

No new 3D homes or walkable interiors, actual in-car objects, autonomous party/schedule logic, functioning smartphone/computer hardware, physical gym animations or permanent real game vehicle restore exist. This is a source prototype and a long-term development project, not the finished game.
