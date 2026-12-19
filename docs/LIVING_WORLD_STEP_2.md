# Living World — Step 2: Convoy Manager

This is an experimental engine-level implementation, not a playable in-game feature.

## Files
- `source/extensions/LivingWorld/ConvoyManager.{h,cpp}`: registers a lead vehicle plus up to four escorts, checks that they have drivers, issues follow/waypoint/hold commands, and cleans registered GTA entity references when destroyed.
- `tests/living_world/ConvoyManagerTests.cpp`: portable tests using mock GTA engine interfaces.
- `tests/living_world/stubs/{StdInc.h,Entity.h}`: mock engine structs/reference behavior.
- `tests/living_world/CMakeLists.txt`: includes the third test suite.

## Running tests
From repository root:

```sh
cmake -S tests/living_world -B build/lw-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/lw-tests --parallel
ctest --test-dir build/lw-tests --output-on-failure
```

Local test result before publishing: 3/3 tests passed with GCC and CMake in the portable mock environment.

## Limitations
- `ConvoyManager` is not wired to menus, key bindings, radar waypoint selection, a pedestrian task manager, or persistent save data.
- Real Windows GTA Reversed build / ASI compatibility and in-game gameplay must still be verified.
- The regression tests validate the command-dispatch logic, not the actual driving behavior of GTA's AI.
- No Rockstar game files or proprietary 3D assets are included.

## Next milestones
1. Inspect Windows build logs and fix any compilation errors.
2. Add opt-in developer trigger to assign a gang NPC driver and order a leader vehicle to a waypoint.
3. Validate CJ as a passenger, then multi-car follow behavior in-game.
4. Save/restore convoy state after successful engine testing.
