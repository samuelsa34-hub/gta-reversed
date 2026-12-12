# Living World — temporarily independent house guests + loaded 3D objects

This iteration continues PR #6's house-party feature. Access from **F7 > Tools > Living World - House Party** after marking an existing walkable home centre and reachable activity stations.

## 30-minute house guest session

1. Recruit regular ambient GTA gang members, bring them near the house (on foot), and create some house activity stations.
2. Select **Let gang members stay here (3 min)**. Up to **three** recruited non-mission NPCs receive native GTA walk-to-station and short chat/look-about/idle tasks.
3. They are **temporarily removed from CJ's gang group**, so ordinary group-follow orders no longer force them to accompany CJ. GTA's temporary mission-protected population classification is used to reduce ambient cleanup; the original \`PED_GAME\` classification is restored at session end.
4. A game-thread update reissues local guest tasks at most every 30 seconds; CJ can go elsewhere during the 30-minute session, even with the F7 window closed.
5. The session stops automatically at 1,800 seconds or if a scripted mission starts. Click **Release guests / rejoin if nearby** to end it early and attempt to return nearby guests to CJ's group.

**Limitations / safety:** This is a bounded, experimental in-memory GTA session, NOT persistent offscreen-world simulation. Unloaded interiors, death, pathfinding, area changes and the GTA mission/game group controllers may still interrupt the occupants. NPCs who are far from CJ at release are restored to ordinary GTA population control and are **not guaranteed to rejoin the gang**. The module does not save temporary NPC pointers. Full Windows/MSVC compilation and in-game regression remain mandatory.

## 3D object binding

1. Select an existing marked station and stand next to a **real dynamic \`CObject\`** in GTA's loaded object pool.
2. Click **Bind nearby physical GTA object to selected station**. The module checks area, distance and height, then holds a safe GTA entity reference, which is invalidated on destruction.
3. Click **CJ: interact with bound physical object** when within 3m of the object and station; the existing native ambient action is requested.

This verifies a real, currently loaded object as the context of CJ's interaction; it still does **not** operate the object's actual game functions, turn on real television models, run console minigames or support all static furniture (which may be \`CBuilding\`, not \`CObject\`). The binding is session-only and never loaded from JSON.

The new pure \`HomeGuestPolicyTests\` suite validates mission/identity/location guards, wrap-safe 30-minute expiry, object range and validity checks.


## Large-estate implementation (new)

The F7 mansion can now attempt to populate the existing marked estate to **12 or 24 guest actors**, in addition to recruited lieutenants, subject to GTA's remaining pedestrian-pool capacity, streaming and NPC collision checks. There are **48** placeable activity stations and a **30-minute** bounded session. At most three planned guests share one station. Visitor/lieutenant counts are displayed separately. The module uses ordinary built-in adult-looking GTA civilian models, releases the requested model streams, and keeps 16 engine ped slots in reserve. The actual achieved count may be below the target if the game refuses a spawn.

The first distinct native activity categories are walking, chatting, looking around and seated ambient gestures (sofa, poolside lounger, cinema). These are **not** functioning PS5, swimming, sleep, barbecue cooking, dog play, cinema playback or explicit sexual acts. Marked stations are design/behavior cues; special 3D assets, pathfinding and physical minigames remain future work.
