# Living World — headquarters transport orders

Stacked on draft PR #17. This first connection between the Director and existing Convoy tool uses a value-only game-thread order; it creates no second vehicle manager or native entity references.

## Try after Windows build validation

1. Configure HQ and assign a recruited lieutenant to Transport / convoys. Bring CJ and the same live follower to that lieutenant's assigned office, on foot, off scripted missions and with zero wanted level.
2. Place a map waypoint on a reachable road. In F7 > Living World - Director > HQ transport choose the transport lieutenant and cruise speed (8–90), then prepare the order. The destination and speed are snapshotted. Only one order may be pending or dispatched. Pending orders expire after five game-timer minutes or may be cancelled; the director also cancels pending orders on issuer loss, unsafe context or conflicting contracts.
3. In F7 > Living World - Convoy, use the existing registration and chauffeur assignment controls and have CJ board the NPC-driven leader as a passenger. Confirm HQ order and dispatch. No automatic dispatch; the leader must be ready and the convoy idle. Existing convoy limits (one leader and up to four escorts) still apply.
4. Both panels report the shared order state. Arrival, interrupted trip, Hold or Clear close an active order; Clear also cancels a pending order. Manual dispatch cannot overwrite an outstanding HQ order. Office routine requests, new meetings and new GPS contracts are blocked while an HQ transport order is outstanding.
5. The HQ trip interrupts when CJ or the driver becomes unavailable, CJ leaves the leader, CJ takes the wheel, a scripted mission begins or wanted level becomes nonzero. Hold is best-effort, and the runtime now rejects hold on a player-driven vehicle.

## Validation

The exact HqConvoyOrder.h and HqConvoyOrderTests.cpp files compiled locally with g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror and the executable exited 0; published Git blob hashes match. Tests cover authorization, immutable pending order, invalid data, duplicate dispatch, completion, cancellation, timeout and timer wrap. CMake registers the new test. An existing runtime test was extended for player-driven Hold; that regression and full suite await CI in this iteration.

Manual checks: verify two-panel consistency, refused dispatch without CJ seated, issuer disappearance, expiration, changed waypoint, manual Hold/Clear, arrival, interrupted trip, reload and original convoy commands. Confirm native task/vehicle behavior and safety on Windows before release.

No automatic chauffeur preparation, remote pickup, automatic garage return, autonomous convoy orders or persistent trip history. The existing ConvoyManager remains the only native owner. Mansion PR #7 remains separate. Keep draft and leave master untouched.
