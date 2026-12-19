# Living World — garage data-integrity recovery

This patch addresses the Garage Registry load/save data-loss risk discovered in the code review.

## Problem
DebugModules::DoDeserializeModules() may hand this module a valid JSON object that contains a malformed vehicle entry or a future unsupported field. The old module discarded the entire vehicles array on the first invalid record but still saved its empty in-memory registry later. The next automatic write could overwrite the user's garage.

## Fix
- On invalid vehicle data, retain the original module JSON object in memory and enter **read-only recovery** mode.
- During recovery, Serialize() writes the untouched original module JSON data back, rather than a destructive empty list.
- The F7 garage UI shows a recovery warning and disables edit controls.
- Restore open/closed UI state independently from record parsing.
- Validate trunk quantities **before** narrowing them to uint16 (reject 65541 rather than treating it as 5).
- Persist nextId, validate that it exceeds all existing IDs, and preserve the monotonic counter after deletions.
- Old files without nextId continue to load using max(existing ID)+1 (historical deleted IDs cannot be reconstructed).

## Limitations
This protects against *semantically invalid but syntactically valid* garage state. The upstream debug module serializer still needs separate atomic file-write and whole-file JSON backup hardening. The garage remains metadata-only; it does not respawn cars or supply in-game objects.

## Tests
GarageRegistryTests.cpp adds counter persistence and invalid-restore regression checks. CI Windows compilation and the full game have not yet been validated. The patch is deliberately isolated from the convoy PR.
