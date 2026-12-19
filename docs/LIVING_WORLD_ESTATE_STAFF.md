# Estate staff — roster, shifts and observed attendance

Stacked on draft PR #20. Reuses the existing social contact registry and HQ center. Adds a session-only staff roster with up to 32 slots (the shared social contact limit is also 32, so other contacts reduce the number of staff that can be created). Eight jobs: chauffeur, bodyguard, security chief, garage manager, maintenance, cook, estate manager, assistant. Lieutenants continue to use the HQ office and meeting tools, not duplicate staff assignments.

## Try after Windows build validation

1. In F7 > Living World - Director, mark the HQ center. In Contacts create a fictional Friend contact. Open Estate staff, select the contact, choose a role and shift start/end in GTA hours, then stand at a reachable work location and assign the post. Posts must be in the same game area, within 120m horizontally and 25m vertically of HQ. Shifts may cross midnight; identical start/end is invalid.
2. Recruit a gang member and stand within 8m, on foot and off missions. Link the closest unassigned recruited follower. Existing lieutenant/staff bindings are excluded in both directions. The roster rejects duplicate actors and checks native reference registration before retaining a pointer.
3. The panel reads GTA's game clock, displays the number scheduled on duty and distinguishes unlinked, unavailable, away from post, observed at post, and off duty. Physical attendance requires a live recruited on-foot NPC within 3m horizontally and 1.5m vertically of its post in the same area. It is an observation, not proof of working.
4. Unlink or remove staff; if a ped dies, leaves the group, or the native entity is deleted, the assignment remains but can be rebound. CJ death or a scripted mission clears live staff links. Remove all staff posts and HQ offices before moving HQ. Roles and shifts survive actor loss only within the session; reload clears everything.
5. The module does not issue native task commands, recruit automatically, spawn new NPCs, integrate fleet driver identity, pay salaries, or save staff metadata to disk. Cooking, maintenance, bodyguard behavior and autonomous schedules require separate implementation and arbitration with the mansion/convoy modules.

## Tests

EstateStaffTests compiled and ran locally with GCC C++20 and -Wall -Wextra -Wpedantic -Werror. Published policy/test blob hashes matched the tested files. Covers ordinary and overnight shifts, invalid inputs, post distance/area/floor, stable binding slots, duplicate actors, failed reference registration, capacity, physical status, reassignment, unlink and cleanup. CMake registers the new test. Windows build, full CI and actual game behavior are not verified; keep draft and leave master untouched.
