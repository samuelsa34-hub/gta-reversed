# Living World — concurrent lieutenant contracts

Stacked on draft PR #11. In F7 > Tools > Living World - Director, recruit two or more distinct gang followers and create two Lieutenant contacts with trust >=60. Select each contact, bind the nearest unassigned follower within 8m, and record a Meeting invitation. Each actor has a fixed-address session-only reference slot; the roster capacity is seven, not a promise that vanilla recruitment permits seven in every save.

## Try after Windows build validation

1. Select the first lieutenant, stand within 5m, place a map waypoint at least 60m away and capture it in GPS contract. Accept the meeting contract.
2. Select the second lieutenant, repeat with a different destination more than 24m from the first. Both contracts remain active with independent 20-minute deadlines.
3. Changing the draft map waypoint must not move existing destinations. The panel displays each active destination in XY coordinates; there is no automatic radar switching or multi-blip rendering yet.
4. Reach one target: only its virtual $2,500 reward and linked contact trust/invitation should update. Reach the other separately. Repeat with the ordinary delivery contract; overlapping active targets must be rejected.
5. Abort only the selected contract. Unbind only the selected actor. If a follower dies, leaves the group, or streams out, its entry and pending contract clear; other entries remain unless CJ dies or starts a scripted mission.
6. Reload/deserialization and module destruction must release all registered references. Verify repeated binding/unbinding and native chat animation during group AI.

## Boundaries

No new actors, mansion rooms, convoy assignment, spoken dialogue, native cash or game-save persistence. This is a draft integration, not a verified playable release. Portable tests exercise fixed-address references with fake actors, capacity, duplicate rejection, independent mission state/deadlines, cleanup, and non-overlapping arrival circles. Full Windows compilation, native reference-pool behavior, NPC streaming, F7 runtime and task interactions must be verified separately.
