# Living World — Household interactions V0.1 (experimental)

## How to try after successful Windows build
Open Tools > Living World - House Party in the existing debug menu. Set a house centre in an already reachable location, then mark activity stations. Select a station, stand within 3m horizontally and 2m vertically, on foot, alive and off scripted missions. Expand Household objects and pets (simulation), select a catalog type and register it at the station. Select an item and use the enabled actions. Each item retains the area code at creation, and interactions require the same area. Up to 256 separately registered objects. Resetting the house centre clears the catalog instances.

78 stable catalog types across living room, kitchen, dining room, bedroom, bathroom, office, cinema, gym, garage, garden, security, pets and utility. Multiple instances of each type are allowed. Actions depend on capabilities:
- Doors, windows, drawers, cupboards, garage doors and gates: virtual open/close; applicable locks require closed state.
- TV, console, speakers, lights, appliances, computer, alarm, camera: virtual power toggle.
- Glass, plates, cups, mirrors and other fragile objects: simulated damage and repair; broken objects cannot be used until repaired.
- Activities, service items and dishes: use and clean; cleanliness decreases with use.
- Containers: abstract unit storage, requires opening where appropriate, respects locks and 100-unit limit. Food/bottles: consume and refill. This is not a transferable player inventory, recipe system or economy.
- Dog/cat: virtual hunger, mood and energy, feed/play/rest. Explicit one-hour simulation step advances pet needs; no real-world/offline time or game clock coupling.

State is stored under the existing house module JSON, version 1. Old saves without household data load empty; invalid data uses existing read-only recovery, preserving original JSON. Stable IDs are never reused until a house reset. No live engine pointers serialized. Existing guest and station controls are unchanged. NPC actions and real-object binding are provided separately by the pre-existing House Party functionality.

## What is NOT implemented
This is a functional state simulation and debug UI, not a finished rendered mansion. It neither creates models nor makes existing models follow virtual state. No actual dog/cat entity, bone rig, pathfinding, pet animation, real broken glass physics, TV media, functional console, cooking animations, utilities network, surveillance, player inventory transfer, house shop, autonomous housekeeping, staff economy integration or physical furniture placement. No PNG/DFF/TXD or other game assets supplied. The house itself must already exist and be reachable. No assets from other GTA titles should be copied without permission.

## Next integration stages
1. Author or obtain legally usable low-poly RenderWare DFF/TXD and collision assets with an explicit license manifest. Map stable catalog types to validated model IDs, room transforms and area codes. Use PNG only as texture source, not as the physical model.
2. Build streaming-safe runtime bindings for multiple entities using safe references; validate model identity, area and station proximity. Separate persistent item identity from runtime pointers. Release references on unload/reset/mission transitions.
3. Add native animation/interaction adapters for chairs, beds, doors, drawers, appliances, breakable glass, dishes and cleaning; map success to state only after engine acknowledgment.
4. Implement properly rigged dog/cat models and a separate bounded pet runtime with navigation, feeding and animation; no animal entities are included in this change.
5. Connect guest/staff schedules, cooking and inventory transfers, expenses, repair jobs, security and garage; retain mission safety and resource budgets.
6. Windows release build, real-game acceptance (including 12–24 guests), save/reload, interior streaming, mission compatibility and low-FPS tests.

## Validation
CTest target: living_world_household_tests (portable C++20). Run:
```sh
cmake -S tests/living_world -B build-house
cmake --build build-house --config Debug
ctest --test-dir build-house -C Debug -R living_world_household_tests --output-on-failure
```
The test covers capability rules, locks, storage, fragility, pet needs, distance/area/mission guards, ID limits and rejected restore. Full game build and in-game acceptance are not established by portable tests. This branch is stacked on the V0.3 integration candidate and should remain draft until validated.
