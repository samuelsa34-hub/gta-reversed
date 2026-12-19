# Living World — Director F7 pilot

This PR adds one concrete gameplay hook to the independent simulation models.

## After a verified Windows build

Open **F7 > Tools > Living World - Director**. Set a GTA map waypoint at least 60 metres from CJ, capture it in the GPS contract tab and start the free-roam delivery. The tool checks CJ's actual world position on each frame even with the F7 window closed. When CJ reaches within 12 metres of the target, MissionDirector completes a one-step delivery and EstateEconomy receives **1,000 simulated dollars**. The mission times out after 15 minutes or is interrupted by a normal scripted GTA mission/death. It never directly overrides Rockstar missions, NPC AI or vanilla cash.

The Police tab accepts simulated witness, plate, clothes and location reports with expiry. Contacts records simulated friendships/lieutenants and invitations. Estate budget handles virtual property purchases and maintenance. These are isolated models; **no police wanted stars, real NPC relationships, object spawns, or in-game money changes** are made.

**Persistence:** only the F7 window-open setting is saved. The simulated scene resets on restart; this deliberately avoids an unsafe new save schema pending the separate atomic-save and recovery PRs.

**Validation:** a new portable C++20 test checks waypoint boundary conditions, invalid coordinates, mission state/reward and social trust integer overflow. These tests do not replace the required full Windows/MSVC game build and real in-game test.

This feature branch targets the all-projects foundations PR, not master.