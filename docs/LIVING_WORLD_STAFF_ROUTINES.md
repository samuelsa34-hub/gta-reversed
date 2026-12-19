# Local estate staff routines

Stacked on draft PR #21. The Estate staff tab now has an opt-in controller for recruited staff. No new NPCs are spawned and no GTA ownership, money or save state is changed.

## Try after Windows build validation

1. Configure HQ, create Friend contacts, assign staff roles and posts, and link recruited followers. Use nearby reachable positions on the same floor.
2. For a bodyguard or security chief, optionally mark a second patrol point more than 5m and at most 15m from the main post, within 1.5m height and the same GTA area. Reassigning the job clears this point. Guards alternate target every 20 GTA minutes, staggered by ID; arrival is not guaranteed.
3. Enable local staff routines. The controller checks every 15 game-timer seconds, scanning in round-robin order and issuing at most two native walk or short ambient stand requests per poll. It never replays missed polls. Staff on shifts of six hours or longer get a staggered 30 GTA-minute break starting three to three-and-a-half hours after shift start. Shorter shifts have no scheduled break.
4. Requests require CJ alive, on foot, zero wanted level, no scripted missions, no Living World contracts, no meetings, no HQ transport order, no active chauffeur service and no registered convoy. The actor must be a live recruited follower, not in a vehicle, within 35m of CJ, 20m of target, and on the same local floor. Priority task slots must be free. Chauffeur roles and all linked fleet drivers are excluded.
5. The panel displays planned phase and patrol target separately from observed attendance at the main post. Off duty, break, disabling routines and unsafe contexts stop new requests, not tasks already issued. Existing group AI can override these requests, and local navigation may fail.

## Validation

Both StaffRoutineTests and the updated EstateStaffTests compiled and ran locally with GCC C++20 and -Wall -Wextra -Wpedantic -Werror. All four policy/test blob hashes match the published files. Tests cover day/night shifts, breaks, patrol phase, gating, polling and timer wrap, round-robin selection, patrol-point validation and reassignment reset. CMake registers the new test target. Native Windows compilation, full CI and in-game validation remain pending.

## Boundaries

No combat, true cooking/cleaning, dedicated animations for individual jobs, automatic pay, automatic shift replacements, persistence or offscreen simulation. Staff remain recruited followers and the GTA recruitment limit still applies. PR #7 mansion activity controller is not integrated; reconcile task arbitration before using both together. Leave master unchanged.
