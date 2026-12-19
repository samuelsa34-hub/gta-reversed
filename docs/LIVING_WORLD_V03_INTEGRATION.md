# Living World V0.3 — integration candidate (not a release)

This draft integrates the existing experimental engine-v0.2 with the director chain through #24, home/guest chain #6/#7/#14, house compile/test fix #13, and save/parking fixes #4/#5. The original branches and master remain unchanged.

## Integrated modules
- F7 Tools: Convoy, Garage, Home & Life, Director, House Party. Both Director and House Party are registered in the same DebugModules instance.
- Convoy escort coverage, HQ orders, local chauffeur pickup/return, fleet selection; the same ConvoyManager retains ownership of vehicles.
- House stations (48), native activity requests and temporary guest sessions (up to 24, subject to NPC pool and safe requests), without detaching recruited followers.
- HQ offices, meetings, individual lieutenant contracts, staff shifts and patrol routines, virtual payroll, economy, and director metadata persistence.
- Atomic DebugModules.json replacement and backup, fail-closed loading, preserved unknown module entries, home/garage recovery and session identity for parking. No native save changes.

## Task arbitration
House follower requests are refused only while something actually uses the same peds: an HQ meeting in progress, a convoy or chauffeur trip that is moving/en route, a pending or dispatched HQ order, or an enabled HQ/staff routine that drives that ped (lieutenants with an office while HQ routines are on, staff while staff routines are on). Merely linked lieutenants, staff or fleet drivers, a parked/registered convoy, an active GPS contract and a read-only Director save no longer block house activities; seated drivers are never targeted because peds in vehicles are always skipped. Every refusal now returns a reason (`HouseTaskBlock`) and the House Party buttons show what to do instead of failing silently. Priority/event/attack/duck task slots must still be free. Civilian requests remain local, skip newly recruited civilians, and respect occupied tasks. Guest reference registration is verified before a task is requested. HQ and staff routines pause only during an active convoy trip (not for a parked registered car) and still skip fleet drivers. These are new-request gates, not a universal scheduler: existing tasks are not forcibly cancelled, group AI may override them, and manually issued commands still require in-game conflict testing. No automatic persistent actors or new 3D mansion assets.

## Validation
- Eleven local GCC C++20 warnings-as-errors executables rebuilt and passed: HouseTaskGate (all 32 combinations), DirectorPersistence, EstatePayroll, EstateStaff, Headquarters, HeadquartersRoutine, HeadquartersMeeting, HqConvoyOrder, ChauffeurService, FleetBindings, StaffRoutine. Exact policy/test input blob hashes matched the integration branch (chauffeur rerun against the updated bridge header).
- 31 distinct CMake test targets, all registered; CI installs nlohmann-json3-dev and requires JSON round-trip tests. Debug module changes now trigger the portable workflow.
- Full checkout/build is unavailable in the local environment (GitHub DNS/network unavailable). The other tests, integrated native MSVC build, disk restart/backup, and gameplay have not been validated locally. Do not mark ready or distribute binaries until checks pass.

## Manual acceptance checklist
1. Build on Windows with the intended GTA SA version; open all five F7 tools.
2. Back up DebugModules.json, configure house/HQ, contacts/staff, vehicles and economy. Restart; check logical data restoration, no resurrected native pointers and disabled routines. Test corrupt root/module and backup restoration in a disposable profile.
3. Invite 12, then 24 guests in a suitable area; observe actual count and resource limits. Confirm recruited members remain in CJ's group. Test protected role exclusions, wanted/mission interruption, departures and release.
4. Register a chauffeur and escorts; test service stop/boarding, HQ order, coverage display, cancellation, driver loss and garage return. Check no pedestrian house commands target reserved actors.
5. Exercise day/night staff patrols, HQ meetings/contracts and virtual salary settlement, including insufficient balance. Repeat with saved data.
6. Re-test vanilla missions, normal traffic and normal GTA save loading. Keep a reproducible log and fix failures before release.

This candidate intentionally preserves the debug-menu interface; no phone UI, 3D property construction or distributable playable build is claimed.
