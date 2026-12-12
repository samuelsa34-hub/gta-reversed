# Living World integration notes

## Status (v0.2.0)
This branch is an actual source modification of GTA Reversed. Two existing game source files are patched:
- source/game_sa/Tasks/TaskTypes/TaskComplexDrivePointRoute.cpp: route-index boundary checks.
- source/game_sa/CarAI.cpp: follower validation, registered target cleanup and follow-distance clamp.

A new experimental adapter, source/extensions/LivingWorld/ConvoyRuntime.cpp, provides the methods FollowVehicle, DriveToWaypoint and HoldVehicle. It is not yet invoked from a key binding, menu, script or gameplay event. CMake recursively enumerates source extensions on regenerate.

## Testing
From repository root, for portable tests:

    cmake -S tests/living_world -B build/living-world-tests -DCMAKE_BUILD_TYPE=Release
    cmake --build build/living-world-tests
    ctest --test-dir build/living-world-tests --output-on-failure

Portable tests use mocks. They do not prove the GTA engine builds or that the game runs. The supported game build requires the Windows toolchain described in the upstream README.

## Technical follow-ups
- Verify game build, game start, camera and AI stability.
- Register a gameplay command that allows CJ to select a driver and a GPS destination.
- Add a multi-vehicle manager and safe references to live vehicles/peds.
- Implement parking, save/reload and robust handling of AI driver disappearance.
- Confirm that changing follow target does not alter game vanilla behavior.
