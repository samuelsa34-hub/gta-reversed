# Smart garage fleet — session-only live vehicle and chauffeur selection

Stacked on draft PR #19. The existing GarageRegistry remains the sole persistent metadata inventory (32 records). The garage module owns stable reference slots linking a selected record to one live car and one recruited chauffeur. No extra vehicle manager, new game assets, persistent actor pointer, or duplicate inventory.

## Try after Windows build validation

1. Register a car in F7 > Living World - Garage, or select its existing metadata record. Recruit a gang member and assign them as driver using the existing Convoy tool.
2. While CJ is a passenger of the stopped exterior car, select the matching record and choose **Link current car and chauffeur to selected record**. A matching model is required; the user explicitly confirms identity (the plate is metadata, not a native identity proof).
3. Exit the car. If it is registered in the Convoy tool, clear that convoy before selecting a fleet car; the existing clear behavior releases vehicles to traffic, and the driver must still be recruited and at the wheel for selection.
4. In F7 > Living World - Convoy choose **Select closest available garage chauffeur**. Selection requires safe on-foot CJ, no conflicting director activities, an empty idle convoy, and an observed stopped exterior car within 300m/25m height, with its assigned live recruited driver and no passengers or boarding activity. The nearest eligible car is selected (ties by lowest record ID), then registered in the existing ConvoyManager.
5. Call chauffeur, wait for the observed stop, and board using the existing control. If the fleet binding or assigned driver is lost during pickup/return, the service interrupts and requests hold. A normal passenger trip remains controlled by the existing convoy logic. A pending HQ transport order can be confirmed once CJ is seated.
6. Unlink a fleet record or forget it to release its live references. This does not itself release a car already owned by ConvoyManager. A later selection requires the record to be linked again.

Duplicate IDs, cars and drivers are rejected. Native reference registration is checked against the entity reference list, so an exhausted reference pool cannot silently leave a new untracked fleet pointer. Native destruction nulls slots; the garage update prunes invalid pairs. Reload/deserialization clears live bindings. The original garage JSON format and recovery behavior remain unchanged.

## Validation and limits

The new policy and test files were compiled locally with GCC C++20 and -Wall -Wextra -Wpedantic -Werror; the executable exited 0 and the published blob hashes matched. The test covers stable slots, duplicates, capacity, nearest selection, ties, invalid scores, simulated native invalidation and cleanup. CMake registers the test. Native game compilation, full CI and actual gameplay remain unverified.

Selection is requested explicitly in the Convoy panel; the HQ does not dispatch vehicles automatically. No vehicle spawning, cross-city pickup, automatic garage parking, persistent driver identity, persistent physical vehicles or automatic fleet schedules. Native AI may move or unload unprotected cars; selection observes their current state, not the saved parking flag. Keep draft and leave master untouched.
