# Living World — local headquarters routines

Stacked on draft PR #15. In F7 > Tools > Living World - Director > Headquarters, mark the HQ, assign personal offices and bind the corresponding recruited GTA followers. Opt in using **Enable local HQ work / break routines**. Disabled by default and after deserialization.

## Runtime behavior

- Each contact has a repeating 90-second work and 30-second break phase, staggered by contact ID. These are elapsed game timer seconds, not time-of-day shifts. The panel displays the planned phase, not a confirmed actor action.
- The scheduler checks at most once per 30 seconds; no catch-up burst after long delays. During work it may request a native walk to the office or an 8-second ambient stand if already there.
- CJ must be alive, on foot, in the HQ area, with zero wanted level, no scripted mission and no active Living World contracts. The actor must be a living on-foot recruited follower linked to the assigned contact. Actor, CJ and office must be on the same local floor (height delta <=2.5m); the office must be within 20m of the actor, and CJ within 35m of both.
- Occupied physical, event-response, primary, attack or duck task slots prevent new task requests. The default task is not removed. Vanilla group AI may still override or prevent the requests.
- Breaks, disable, departure and unsafe contexts stop new requests only; they do not forcibly abort tasks already owned by the native engine. The go-to task may be blocked by geometry or remain active beyond the scheduled phase. No teleportation, cross-floor routing, forced group removal, or persistence.
- This remains separate from the mansion activity controller in PR #7. Do not enable both controllers together once integrated without an arbitration layer.

## Validation

The exact new portable policy and test files match the Git blob hashes of the files compiled locally using g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror. The executable exited zero. Tests cover phase boundaries, stagger, disabled state, cooldown, timer wrap and action eligibility.

After Windows CI, manually test with two followers in reachable same-floor offices. Check work and break phases, occupied native tasks, no requests during contracts or wanted levels, death/unbinding, disabled state, blocked paths and game reload. No claim of tested native movement, actual desk work, remote NPC simulation, meetings, or convoy dispatch. Keep draft until Windows and in-game validation.
