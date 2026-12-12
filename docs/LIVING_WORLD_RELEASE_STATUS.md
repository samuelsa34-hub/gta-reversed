# Living World — consolidated development status

**Snapshot: 2026-12-12.** Source changes and test code are published to the personal GTA Reversed fork; this document does not imply Windows compilation or GTA gameplay has been verified.

## Implemented code (experimental)

| Area | Source implementation | Current limitation |
| --- | --- | --- |
| Engine safety | CarAI follow-target reference cleanup and route index guards | Windows gameplay regression not confirmed |
| Convoy engine | Registered leader plus up to four escorts, road-follow AI, GPS, speed handling, safe cleanup, lost-car recovery | AI responses require live GTA validation |
| Chauffeur | Use a recruited CJ follower to request a driver's task; request CJ's GTA passenger-entry task | Does not spawn a driver or guarantee an NPC completes the task |
| Trip management | GPS dispatch, distance-based arrival, hold/interruption, escort recovery throttling | No long-term save/reload of a live convoy |
| Vehicle registry | Up to 32 vehicle records, names, unique plates, garage assignment, parking position metadata | Does not create or protect game-world vehicles |
| Cargo | Fictional per-vehicle manifest, 12 item types and validated quantities | Not GTA weapon, bag or trunk inventory transfer |
| Property prototype | Villa, penthouse, manor and castle entrance markers, planned rooms, door/light/device state | No physical buildings, collisions, navmesh or walkable interiors |
| Gang prototype | Seven follower planning slots, day/night desired activities; native group gathering | No autonomous schedule executor, parties, household behaviors or relationships |
| Lifestyle prototype | Device-time tracking, exercise minutes, prototype fitness score | No physical devices, exercise animations, real GTA stat or body changes |
| Save recovery | Read-only preservation of semantically malformed garage JSON and persistent next vehicle ID | Does not prevent corruption of the entire DebugModules.json file |

## Already discussed, not yet implemented

- Real garage storage/despawn/respawn, vehicle ownership, paint and customization, condition, insurance, resale, money and durable item inventories.
- Fully accessible modern houses, villas, penthouses, manors and castles; beds, kitchen, bathrooms, pools, games, computers, music and phones with functional interactions.
- Gang members who enter a house with CJ, independently use rooms, cook, play games, throw parties, stay overnight, guard property and develop relationships; family systems.
- Gym activities that change CJ's muscles/fat/appearance and clothes, with gameplay animations.
- Licensed or original modern cars, SUVs, aircraft and helicopter escort; maps and graphical updates.
- Fictional mission chains and advanced police identity/vehicle investigation, masks and disguises.
- Long-term GTA save-game integration, gameplay HUD and input UX, performance, crash recovery and distribution packaging.

## Release gates — all required

- [ ] Portable test suites pass on the final consolidated commit.
- [ ] Supported Windows/MSVC full-game compilation passes on the final commit.
- [ ] GTA launches and F7 tools load without crashing.
- [ ] CJ driver/passenger, GPS, convoy follow/regroup, mission safety tested in game.
- [ ] Registry loaded/saved multiple times, malformed JSON backed up, no silent data loss.
- [ ] Restore an actual vehicle, enter physical interiors and run real NPC schedules before advertising those features as playable.
- [ ] Crash/performance profiling, compatibility and game-asset license review.

**CI status at snapshot:** previous Actions runs were queued. The GitHub Actions result for this consolidation must be checked separately. Do not equate unit mocks with a Windows game build.
