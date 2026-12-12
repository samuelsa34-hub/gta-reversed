# San Andreas: Living World — development scope

This file is a design backlog. **Only the route safety fixes and a small convoy runtime adapter are coded in v0.2.0. No gameplay UI or playable convoy is available yet.**

## Prerequisites
- Build this fork with the supported GTA Reversed Windows toolchain and a legally owned copy of GTA San Andreas.
- Execute portable safety tests, then a full engine build and in-game regression checks.
- Track code provenance and asset licenses; do not redistribute Rockstar game assets.
- Make experimental features opt-in until their in-game behavior is validated.

## 1. Convoy AI
- CJ as a rear passenger, gang NPC as driver, GPS waypoint control, 2–4 following vehicles.
- Board/hold/follow/destination/regroup/park/return-to-base states, robust recovery and persistence.
- Modern SUVs and sedans, optional fictional armor and air escort in later versions.

## 2. Vehicle ownership
- Persistent vehicle IDs, registration, garages, condition, resale mechanics, trunk storage, money and items.

## 3. Property and interior
- Villas, penthouses, manors and castles; rooms, doors, beds, pools, TVs, computers, tablets and smart devices.
- Interactive furniture with collision, animations, navmesh/waypoints and persistent object states.

## 4. Autonomous gangs and family
- Invited gang members using kitchens, poker tables, pool, gaming areas and meeting rooms.
- Recruitment, schedules, relationships, family and age-appropriate children NPC behaviors.

## 5. Missions and police
- Fictional scripted business missions, bank/jewelry robberies and prison breakout scenarios.
- Police who distinguish a suspect's identity from a vehicle description; masks/disguises and longer-term investigations.

## 6. Fitness and graphics
- Gym exercises, body morphs and clothing variants; new original/licensed 3D assets, vehicles and aircraft.

## Release gates
1. Unit tests.
2. GTA Reversed Windows build.
3. Manual in-game functional and save/reload testing.
4. Crash/performance profiling.
5. Licensing and distribution review.
