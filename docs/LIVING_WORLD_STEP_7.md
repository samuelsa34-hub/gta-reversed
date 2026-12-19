# Living World — Step 7: automatic escort recovery (experimental)

The registered convoy now checks the distance between each NPC-driven escort and the leader while en route. If an escort falls between 100 and 1000 metres behind it, the manager reissues GTA Reversed's existing FollowVehicle order. This happens at most once every 5 seconds for the entire convoy, including safely across the 32-bit clock wraparound. It never teleports a vehicle, spawns traffic or takes control of a player's car.

The feature is connected to the existing debug module's pre-render Update() and shows a cumulative recovery-command count in the F7 panel. It is disabled while stopped, arrived or interrupted. Destroyed/missing vehicles and unavailable drivers are handled conservatively by the existing convoy logic.

**Tests:** The new EscortRecoveryPolicyTests suite checks exact distance/cooldown boundaries and invalid floating-point distances. ConvoyManagerTests now exercises the new runtime and cleanup behavior.

**Unverified:** Full Windows GTA Reversed build and real in-game driving/regression remain pending. A recovery command is only an AI request, not proof the escort catches up. Do not merge this draft feature into master before Windows and gameplay validation.
