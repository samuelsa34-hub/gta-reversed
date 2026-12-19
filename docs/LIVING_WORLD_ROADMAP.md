# San Andreas: Living World — prioritized roadmap

The published experimental engine and F7 modules are summarized in [release status](LIVING_WORLD_RELEASE_STATUS.md). **This is a work plan; an unchecked item is not already implemented or playable.**

## Priority 0 — stabilize before broadening
- [ ] Get successful portable C++ tests on the exact current integration commit.
- [ ] Resolve the Windows/MSVC compile backlog and any remaining build errors; run the mod in GTA San Andreas on Windows.
- [ ] Check and fix runtime crashes, stolen/scripted vehicle ownership, mission interference, native tasks, and vehicle reference lifetimes.
- [ ] Harden the whole-file `DebugModules.json` writer using backups/atomic replace; migrate metadata to actual game save data if appropriate.

## Priority 1 — playable chauffeur, convoy, and vehicles
- [x] Experimental convoy, gang chauffeur boarding, waypoint dispatch, arrival, escort recovery and safe reference management **source code**.
- [ ] Prove the full chauffeur journey (CJ seated, escort follows, stops at arrival).
- [x] Vehicle registry, garage coordinates, fictional cargo manifests **metadata only**.
- [ ] Make a physical garage with streamed vehicle respawn, persistent entity state, real car ownership, customization, cargo transfer and saving.
- [ ] Modern original/licensed car and aircraft assets, escort configuration, towing and repair.

## Priority 2 — walkable properties
- [x] Design records for villas, penthouses, manors and castles, with room and device-state metadata.
- [ ] Implement physical world entrances, model streaming, interiors, doors, collision, navmesh and room traversal.
- [ ] Beds, sofas, bathrooms, kitchens, smart electronics, home theaters, pools, game tables and functional object interactions.

## Priority 3 — living gang and social simulation
- [x] Desired member day/night activity plans and native group-gather action.
- [ ] Execute valid tasks and monitor state changes for group members, including home/party/gym/guard/sleep activities.
- [ ] NPC relationships, visits, celebrations, invited household guests and age-appropriate family behaviors.

## Priority 4 — gym, devices, graphics and missions
- [x] Fitness/device **tracking metadata only**.
- [ ] Physical gym actions, body morphs, clothing variants and fitness stat effects.
- [ ] In-game original phone/tablet/computer interface with apps, headsets and televisions.
- [ ] Fictional scripted missions, advanced suspect/vehicle police investigation and disguise logic.
- [ ] Asset licensing and original visual/audio improvements.

## Release policy

Keep `master` unchanged until Windows compilation, gameplay testing, save/reload and licensing checks succeed. Continue development on `living-world/engine-v0.2`; track each change in a PR and automated tests. Never call a metadata feature a functioning physical game system.
