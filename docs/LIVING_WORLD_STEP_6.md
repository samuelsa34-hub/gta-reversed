# Living World — Step 6: experimental convoy trip completion

The F7 convoy module now updates while the debug menu is closed. After dispatch, it checks that CJ remains a passenger, a living NPC chauffeur is at the wheel, and the lead vehicle is within 12m horizontally of the target GPS position. If the destination is reached, it requests a best-effort Hold on all registered vehicles and reports Arrived. If CJ exits or the driver becomes unavailable, it requests Hold and reports Interrupted.

This uses the original GTA Reversed driving AI. It does not create traffic, vehicles, pedestrians or game assets, and it does not persist trips across saves. The new portable TripProgressTests suite verifies the completion policy. Full-game Windows compilation and in-game tests are still required; do not merge to master prematurely.
