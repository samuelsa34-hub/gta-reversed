# Living World — City Life & Open Buildings V0.1

## In-game prototype (Windows build and playtest pending)
Open Tools > Living World - Director > City life. Read the actual engine portal pool (total records, enabled/time-visible records and up to 20 nearby coordinate candidates). A portal is not a unique building, and visibility is not proof of accessibility. Existing native transitions remain unchanged; no forced unlock, teleport, native door creation or changes to saves. Use ordinary GTA entry markers. The list may include overlapping interior coordinates.

Nearby living native civilians are counted by area and floor. An explicit greeting requests a three-second native chat task only for a nearby game-created civilian who is not in a vehicle, grouped, reserved by Director, or occupied in protected task slots. No persistent ped pointer, generated speech, or arbitrary script ped mutation. Disabled during native missions, transitions, wanted levels and Director recovery/busy contexts. Native animation availability must be playtested.

## Portable simulation/authoring
28 venue archetypes with opening hours, access rules, occupancy caps and six-room or zone plans; six role-based routines with daily activities and staggered schedules; deterministic six-person virtual household (adults, children, senior). Children are only virtual age-appropriate school/family schedule records, not native spawned models. Registry supports 4096 candidate building records with unique IDs, coordinate validation, asset IDs and explicit verified flag. It is an authoring policy, not a loaded map or a count of available buildings. Eight named interaction types are reserved vocabulary; only the native greeting is connected in this revision. Simulation preview does not produce actual peds or geometry, save invitations, or alter doors.

## Next integration milestones
1. Export an inventory from the player's legal GTA SA map IPL/IDE data: building IDs, native entry points, exterior collision, model IDs and already accessible interiors. Deduplicate entry/exit pairs and shared interior templates; measure unique walkable buildings, rather than advertising a portal count.
2. Build original or appropriately licensed modular interior DFF/TXD/COL assets and room graphs. Validate door thresholds, collision, nav paths, return exits, room placement and streaming before registration. Do not copy GTA VI assets or proprietary code.
3. Prototype a small district (10-20 actual new validated entrances) via the native CEntryExitManager and correct paired exit handling; test entering, exiting, reload, mission compatibility, pool limits and collision. Expand in waves to 100, 500 and 1000 only after measured stability. Exterior shells alone cannot be opened into playable interiors.
4. Tie building/household IDs to persistent virtual schedules, instantiate only nearby adults on approved nav anchors, maintain hard actor/asset budgets, release refs on unload, and protect mission actors. Family/child content needs appropriate original models and strictly nonviolent, age-appropriate activities; no native child spawn until this is implemented.
5. Connect generic social dialogue and relationship memory, invitations, directions, shops, work, public services, fishing, sports, transport and household activity props; native actions only after task, collision and reservation checks.
6. Add LOD and streaming metrics, save schema/versioning, restart and regression tests, UI/keybinds, and manual Windows gameplay acceptance.

## Sources
- https://www.rockstargames.com/VI — observable game presentation only; proprietary implementation not available.
- https://www.theverge.com/entertainment/1035806/grand-theft-auto-6-rob-nelson-interview — developer interview on world detail.
- https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/EntryExitManager.cpp
- https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Interior/InteriorGroup_c.cpp
- https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Streaming.cpp

## Tests
Portable target: `cmake -S tests/living_world -B build/city-life-tests`, then `cmake --build build/city-life-tests --target living_world_city_life_tests`, then `ctest --test-dir build/city-life-tests -R living_world_city_life_tests --output-on-failure`. Test source registered; execution not verified in this session. Native build, gameplay and performance are unverified.

## Native portal capacity and map inventory
The fork's EntryExitManager.cpp initializes a pool of 400 records. 4096 policy registry slots do NOT expand this native pool. Increasing the pool or rotating portals requires a dedicated compatibility investigation (indices, links, save/load, quadtree, active transitions, scripts). Do not resize blindly.

Read-only text IPL inventory: `python tools/living_world/audit_city_portals.py /path/to/GTASA --out /path/outside/game/portal_report.json`. This intentionally excludes binary IPL and archives, reports malformed rows and duplicate candidates, and does not infer a walkable-building count or edit the game. It scans all text IPL files, including possibly inactive ones.

For original interior asset authoring, DragonFF (https://extensions.blender.org/add-ons/dragonff/) and INU Tools (https://extensions.blender.org/add-ons/inu-tools-gta-sa/) are candidate Blender pipelines. Verify licensing and export/collision compatibility before integrating. No third-party code or assets imported here.
