# Living World — Step 5: Assign an already recruited group follower as chauffeur

## Opt-in developer menu

F7 > Tools > Living World - Convoy > Assign group follower as chauffeur (empty car)

This action searches for a parked, empty automobile within 25m of CJ and a living on-foot **follower already in CJ's group** within 30m of that automobile. If found, it requests a native GTA task sequence:
1. CTaskComplexEnterCarAsDriver
2. CTaskSimpleCarDrive

It also registers that vehicle as convoy leader. After the NPC actually enters, the existing **Ask CJ to board leader as passenger** and **Dispatch** buttons can be used.

## Safety and verification

- No new pedestrian, vehicle, model or Rockstar game asset is created or packaged.
- The player must be on foot and not on a scripted mission.
- Candidate car must be stopped, without a driver, passengers or any pending entrants.
- This is a task *request*, not verified completion; group AI can interrupt it.
- Recruited companions are not created/recruited here; use GTA's existing normal gang-recruitment gameplay.
- The manager does not persist chauffeur assignments across game saves.
- The full Windows GTA Reversed build and in-game scenario still require validation.

The fifth portable CMake suite tests assignment eligibility and distance boundaries.

## Departure readiness (same development step)

The F7 panel displays whether an NPC chauffeur is at the wheel and CJ has completed boarding the registered leader. Dispatch refuses to start until both are true. This prevents a just-assigned chauffeur from leaving without CJ. This is a debug-only guard; in-game behavior is still unverified.
