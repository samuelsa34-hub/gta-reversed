# Living World — Step 4: Chauffeur passenger-entry experiment

This builds on the F7 debug convoy panel in the GTA Reversed fork.

## What was implemented
- F7 > Tools > Living World - Convoy > **Ask CJ to board leader as passenger**.
- A game-facing function checks that CJ is on foot and not on a mission, the selected leader is an automobile with a living NPC driver, is parked within 12 world units and has a free seat.
- Prefer rear-left or rear-right passenger seats, then the front passenger seat.
- Enqueue the existing CTaskComplexEnterCarAsPassenger task with the chosen entry door.
- Add a portable unit test suite for seat selection.

## How to exercise it (once a full Windows game build succeeds)
1. Use GTA San Andreas original compatible with GTA Reversed on Windows.
2. Arrange an eligible automobile with an NPC in the driver seat, parked near CJ.
3. Press F7 and open Tools > Living World - Convoy.
4. Register the nearby NPC-driven car as the leader.
5. Click "Ask CJ to board leader as passenger".
6. Close the menu and observe whether CJ enters by the normal door animation.
7. Once seated, choose a map waypoint, return to the panel and select Dispatch.

## Limitations
- Driver NPC spawning, recruitment, loyalty checks and personal ownership are **not implemented**.
- Boarding is an asynchronous game task; a successful return means the request was submitted, not that CJ is seated.
- The prototype does not protect against mission scripts, interruptions after the request, NPC AI behavior changes or saves beyond its initial guards.
- Full GTA Reversed Windows/ASI compilation and in-game verification are still pending.
- No new meshes, vehicles, or Rockstar assets are distributed.

## Portable tests
Run CMake from the repository root:

    cmake -S tests/living_world -B build/lw-tests -DCMAKE_BUILD_TYPE=Release
    cmake --build build/lw-tests
    ctest --test-dir build/lw-tests --output-on-failure
