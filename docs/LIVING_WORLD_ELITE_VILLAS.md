# Elite Villas V0.1 — nine fictional estates

All owners are fictional. Districts are design proposals in the San Andreas game map, not verified entrance coordinates. The C++ catalogue is the source of truth. Staff, rooms, vehicles and equipment are targets, not spawned content.

| Estate | Owner | District | Floors / beds / baths | Garage | Security | Staff (guards / domestic / chauffeurs) | Guests |
|---|---|---|---|---|---|---|---|
| Casa Moretti | Salvatore Moretti | Mulholland | 3 / 6 / 7 | 8 | 5 | 8 / 5 / 2 | 16 |
| Neon Palms | Rafael Cortez | Paradiso | 2 / 5 / 6 | 10 | 4 | 6 / 4 / 1 | 24 |
| Blackwood Retreat | Nikolai Volkov | Vinewood hills | 3 / 7 / 8 | 8 | 5 | 10 / 6 / 2 | 12 |
| Gold Record Estate | Malik Saint | Richman | 3 / 6 / 7 | 12 | 3 | 4 / 6 / 2 | 24 |
| La Belle Vue | Elena Rossi | Vinewood | 2 / 5 / 6 | 6 | 3 | 3 / 5 / 1 | 16 |
| Cloud Nine House | Jordan Blake | Santa Maria Beach | 3 / 4 / 5 | 6 | 2 | 2 / 3 / 1 | 20 |
| Apex Residence | Marcus Vale | Calton Heights | 3 / 5 / 7 | 8 | 4 | 6 / 4 / 2 | 12 |
| The Meridian | Victor Lang | Prickle Pine | 2 / 6 / 7 | 8 | 4 | 5 / 5 / 2 | 14 |
| Ironcrest Manor | Amara Bennett | Whitewood Estates | 3 / 8 / 9 | 12 | 4 | 7 / 8 / 3 | 18 |

## Implemented
- Nine stable catalogue entries in EliteVillaCatalog.h, with individual room lists, fleet concepts, equipment, event times and mission concepts.
- Independent entrance survey, area, reputation and visit counter; no reuse of PropertyRegistry's eight-slot limit and no reset of CJ's own household.
- Game clock determines local event availability, including midnight rollover. Prototype simulated introductions increment reputation by five; high-security villa visits require reputation 20. These are repeatable debug controls, not final progression design or a real invitation system.
- Safe, on-foot, off-mission, same-area, near-entrance checks in existing House Party debug menu. No teleportation, physical doors or NPC manipulation.
- Versioned save data under eliteVillas; absent data defaults to empty records, invalid records follow the existing read-only recovery path. No engine entity pointer serialized.
- Portable CTest target living_world_elite_villa_tests.

## Game integration plan
1. Survey nine actual sites in a test copy of GTA; confirm terrain, interiors, streaming and navigation. Each estate must have a distinct map anchor; do not assume proposed districts have usable land.
2. Author nine distinct architecture meshes, floor plans, DFF/TXD/COL, doors and entrances; use the existing household source asset pipeline for furniture. Survey per-room world coordinates and interior area codes; never copy one set blindly across properties.
3. Extend the existing single-home HouseActivityPolicy and HouseholdState into independently saved per-estate instances. Retain the player's home unchanged. Add area-safe activation and unloading for only the locally visited estate.
4. Instantiate each fictional owner, distinct staff and guest profiles, model IDs and authorized asset manifests. Use bounded NPC and vehicle pools, release temporary actors when leaving, and avoid mission conflicts. Fleet strings are design targets, not allocated model slots. Staff and garage capacities are maximum design targets, not simultaneous live spawns.
5. Connect owner events to existing director, staff, garage and guest systems. Use abstract fictional mission contracts, with success/failure states and meaningful progression rather than repeat-click reputation farming. Validate navigation and indoor collision first.
6. Windows full build, save migration, in-game property survey, rendering, frame rate, streaming, guest capacity, mission compatibility.

No new architectural DFF/TXD/COL, actual map placement, physical access, native owner NPCs, vehicles, independent household inventory or mission dispatch were produced by this PR. No claim of nine playable villas. Tests authored, execution pending. Keep draft until CI and manual acceptance succeed.
