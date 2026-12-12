# Fictional air and naval facilities — prototype

Catalogue now includes 18 amphibious candidates, 35 fighter candidates, 12 bomber candidates, 3 fictional aviation ships. Aircraft include modern, historic and developmental models, not a claim that all are operational. The names are art/game targets; no military performance parameters or real base layout are included.

## C++ sandbox

Six independent fictional facility presets: two airfields, a naval station and three carriers. Each preset retains its own simulation state while switching between facilities during a session. Individual crew IDs and duties are listed in the debug UI (not native peds); changing shifts is refused while aircraft are airborne. Crew role counts (pilots, technicians, deck teams and services) vary by day/night shift. A session-only simulation in the Garage debug UI tracks finite hangar capacity, takeoff/recovery, training completion after three recoveries, and an abstract five-point arcade facility challenge which assigns a simulated control flag. Active activities block changing facility; aircraft cannot be duplicated or lost in inventory. No native NPCs, entities, missions, world placement, ship navigation, save persistence, flight physics or real access procedures are implemented. The control challenge now uses a fictional symbol-matching mini-game rather than awarding points directly. It can be started for any of the six fictional facilities, and the reward is a simulated control flag only.

## Native acceptance backlog

Build original fictional carrier and base environments with interior hangar, bridge, crew quarters, canteen, medical room, maintenance workshop, and recreational spaces. Export separate world meshes and collision; define fictional world anchors, streaming sectors and pedestrian path graphs; map crew slots onto actual GTA peds, task scheduler and bounded spawn budget. Native deck surface, aircraft docking, transition between water and air (ICON A5), launch/recovery animations, save persistence, and an entirely fictional arcade mission require integration and in-game validation. No real military facility coordinates or intrusion methods are modeled.

## Source art published

Original stylized OBJ blockouts: Ocean Crown carrier exterior, ICON A5-inspired amphibious visual prototype, fictional airfield scene, and seven isolated modular interiors (hangar, lounge, crew quarters, canteen, clinic, workshop and recreation). The interior kit is deliberately not a connected floorplan. Five additional licensed aircraft GLB sources are imported. Geometry is art-only; no DFF/TXD/COL/IPL, native navigation or collision, flight or ship physics. The facilities use fictional game environments, not real bases.

Portable C++ regression scenario compiled and executed locally with GCC C++20 and strict warnings. Exact Git blob hashes checked against the locally compiled header and test. Native MSVC and in-game validation remain pending.

## Interior gameplay update

The Garage debug menu now contains a virtual room browser, 11 room types (availability depends on site), individual simulated crew distribution derived from duties and day/night shifts, seven room interactions, and bounded energy/wellbeing/morale counters. Room states and activity counters are independent for each of the six sites, session only. Flight crews on duty outside the interior are excluded from occupancy. An ICON A5-inspired environment-token simulator models ground/air/water/air/completion as an abstract game challenge; no native flight physics. A symbol-matching arcade challenge grants a fictional facility control flag after five correct inputs, with no native ship transfer or actual intrusion behavior. All active native-world placement, actor/task binding, physics, and save integration remain pending. Two additional fictional carrier exterior blockouts are provided in assets/facilities/source. Existing Ocean Crown art remains in assets/transport/source/original. All three are visual prototypes.

New portable tests verify room availability, NPC occupancy invariants across shifts and flight states, interaction gating, independent room state, amphibious sequence and symbol matching. CI and MSVC validation pending.

Two further licensed GLB aircraft source meshes (F-15 and Gripen) are included with upstream blob hashes and CC0 provenance. The transport manifest now contains 30 source models (23 licensed imports, 7 original prototypes); the additional facility art scenes are separate. No native installation is implied.

## Native civilian room preview (experimental)

An explicit Garage UI button now attempts to place ONE civilian visitor using the existing native HouseGuestManager/CPopulation factory at a player-selected clear position in the existing game world. The preview is restricted to ordinary social rooms (lounge, quarters, canteen, briefing and recreation) with simulated occupancy. It does not instantiate the facility art, create military personnel, bind an individual simulated crew ID or support physical boarding. Stops on mission, wanted level, vehicle entry, area change, leaving 30m/4m, room/site/shift changes or expiry; live refs are released on reload and shutdown. Failed newly created visitor placement now deletes the uncommitted actor rather than leaving ambient orphans. Existing successful guests are released back to normal population ownership, not deleted. This path reuses verified APIs by inspection but has NOT compiled in MSVC or run in game. Manual test on a clear existing room is required before any broader crew integration.

## Visual art V2

Fifteen additional original OBJ scenes in `assets/facilities/visual_v2/`: three carriers, three fictional installation exteriors, nine furnished modular room cutaways. 6,406 vertices, 9,944 triangles, 717 object groups. They are in arbitrary art units, with 19 solid material definitions, not real base plans or connected GTA interiors. No native collision, LODs, textures, DFF/TXD or placement. The generator is deterministic and can be re-run with Node.js. Read-back geometry validation checked all fifteen published files against their manifest (counts, finite vertices, face indices, nondegenerate triangles, materials and bounds); automated regeneration and geometry tests added, not yet executed in CI. The earlier prototypes remain for comparison.

## Native static room conversion adapter

The nine modular room cutaways now have a dedicated offline adapter under `tools/facility_art/`. It validates source vertices, groups, material names, triangle indices and manifest bounds; prepares a single 128×128 opaque palette texture with per-face UVs; and uses the same DragonFF export operators as the household asset branch (#44). The output draft contains one DFF, TXD and COL3 per selected room, plus a PNG atlas and SHA-256 report. Native filenames lwfr01–lwfr09 are labels only, not allocated model IDs. The source ships and bases are deliberately rejected by this static converter. A full-size moving ship, an aircraft, or a connected interior requires a different native runtime.

Preflight from repo root: `python tools/facility_art/facility_export_core.py --source assets/facilities/visual_v2`.

With a compatible DragonFF-enabled fresh Blender 4.x background session:

```sh
blender --background --python-exit-code 1 --python tools/facility_art/export_static_rooms.py -- --source assets/facilities/visual_v2 --output facility-rw-draft --room lounge
```

Remove --room to request all nine rooms. Output must not exist; failure removes the newly created output directory. No changes to GTA files or ID tables. Collisions use original decorative triangles as a draft, not a validated walkable mesh. DFF/TXD/COL outer header checks are not a full native validation. The adapter has not been run with Blender/DragonFF here. No actual RenderWare output is shipped. Test first in a separate game installation after surveying a suitable location and reserving unused native IDs.
