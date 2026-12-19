# Personal chauffeur service (experimental)

In the F7 Living World - Convoy panel:
1. Recruit a gang member and assign them as driver of a nearby empty car. Wait for the NPC to get in. Register only one car for the chauffeur phase.
2. On foot in the exterior world, stand at an accessible roadside location and choose **Call chauffeur to CJ's roadside position**. Stay within 6 m horizontally and 2 m vertically of the point.
3. The registered car drives to the point using the existing convoy manager (cruise setting 20). Once within 6 m and 2 m height, a hold is requested. Arrival is confirmed only after the observed vehicle motion falls below the stop threshold. Board using the existing passenger control.
4. Proceed with a manual trip or confirm a pending HQ order. Escorts may be registered after the chauffeur phase ends.
5. For a return, first mark an accessible exterior location near the garage with **Mark garage return point at CJ**. After a later trip, exit near the registered car and use **Send chauffeur back to garage marker**. The car returns without CJ aboard.

Both unoccupied legs are limited to a starting distance of 300 m horizontally, 25 m vertically, and a three-minute deadline. They require a living recruited driver, an available passenger seat, no other passengers or boarding activity, an intact engine, exterior area, and a safe on-foot CJ (no scripted mission or wanted level). The pickup stops if CJ leaves the marked waiting zone. A pending HQ order can coexist with pickup but not with garage return; new HQ orders, meetings, contracts and office routine requests are blocked while a service leg is active. Active trips, service cancellation, and Hold/Clear are handled separately. No new vehicle ownership or native references are introduced.

Limitations: session-only garage marker, one car during pickup/return, no new vehicles or remote streaming, no automatic garage parking or route feasibility check, no phone UI, no automatic boarding, no persistent chauffeur identity. Native GTA traffic and recruited-driver AI can override or fail to execute orders. Select a reachable roadside point rather than an interior or inaccessible location. Hold is best-effort; cancellation is not a guarantee of instantaneous braking.

## Verification

- Portable ChauffeurServiceTests compiled and ran locally with GCC C++20 and warnings as errors; covers start validation, fixed pickup point, stopping/arrival separation, interruption, cancellation and timer wrap.
- Added a ConvoyManager regression case for single-car stop confirmation and escort rejection. It is registered via the existing manager test target; full CI has not yet been run locally.
- Manual Windows/game verification is still required: assign NPC, pickup, leave waiting zone, driver exit/death, timeout, board, HQ dispatch, garage return, mission/wanted interruption, Clear/Hold.
