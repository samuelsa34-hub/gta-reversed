# Living World — Step 9: vehicle trunk cargo manifests

The existing F7 > Tools > Living World - Garage debug panel now supports per-vehicle **cargo metadata**. Select a registered vehicle and add or remove a named item plus quantity (1-99); up to 12 unique item types per vehicle. Item-name matching is ASCII case-insensitive, so `First aid` and `FIRST AID` share one slot. Duplicate or corrupt cargo entries and excessive quantities are rejected during transactionally validated restore. The module serializes cargo into GTA Reversed's existing DebugModules.json state; records from step 8 without cargo remain loadable.

**Important limitation:** this is a fictional inventory manifest only. It does NOT remove, grant, duplicate, equip or spawn actual in-game objects, weapons or money. The physical trunk, collision/door animations and integration with Rockstar inventory systems are not yet implemented. The registry also does not preserve the game-world vehicle entity across save/load.

The expanded GarageRegistryTests passed locally with GCC C++20 and warnings treated as errors. A full Windows game build and live GTA validation remain mandatory before merging the draft PR.
