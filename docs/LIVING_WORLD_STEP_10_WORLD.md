# Living World — Step 10B: home, gang and lifestyle prototypes

F7 > Tools > Living World - Home & Life now provides:
- **Property designs**: mark CJ's current world position as the entrance of a villa, penthouse, manor or castle; create up to 16 named room types; store toggleable planned light/door/entertainment states. This does **not** create new map geometry, doors, collision, navmesh or an accessible interior.
- **Gang plans**: configure daytime/nighttime desired activities for seven follower slots. This is a stored plan only, not scheduled NPC AI. The separate **Gather recruited members around CJ** command calls an existing GTA Reversed group behavior and is disabled during scripted missions.
- **Lifestyle**: record device-use and gym training minutes for phone, tablet, computer, TV, headphones, cardio, strength and mobility; persistent prototype fitness score. Does not change CJ's real body morph, GTA statistics, animations or spawn physical devices.

All design data uses the existing GTA Reversed `DebugModules.json` module serialization; invalid input is rejected transactionally. A portable `WorldSystemsTests.cpp` suite verifies the underlying model. The real Windows game build and in-game workflow remain unverified.

**Roadmap to true gameplay**: license-safe 3D interiors and object interaction, collision/navmesh + room entry, gang scheduler issuing and monitoring native Ped tasks, interactive phone/computer/Gym animations, persistence in actual savegame slots. Do not equate this developer dashboard with feature completion.
