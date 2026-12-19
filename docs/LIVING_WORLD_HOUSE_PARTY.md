# Living World — Home social life and convoy security prototype

## Opt-in F7 tools in the existing game world

### Home Party
1. Go to a reachable room of an **already existing** GTA property, on foot and off mission.
2. F7 > Tools > Living World - House Party > Set CJ position as house centre.
3. Walk around the **already walkable** rooms and mark up to 12 **virtual** stations: lounge, TV, video games, kitchen, music/party, fitness, computer.
4. Recruit gang members using normal GTA gameplay, keep them nearby and click **Give gang separate house activities now**.
5. The module requests GTA native **walk-to-point** and **chat/look-about/stand** tasks for recruited on-foot members, distributing them round-robin over activity spots. CJ is free to move while they execute these requests.
6. Optionally start a local activity loop: it re-requests tasks at most every 30 seconds, **only while CJ is nearby and off mission**. Stop the loop before starting any mission. It does NOT work while CJ is far away and it does not prevent the game's group-follow AI from superseding tasks.
7. CJ can stand within 3 metres of a marked station and request a short native ambient animation via **CJ: use selected nearby station**.

The home centre and virtual station positions are saved in the tools' JSON settings, with invalid input preserved read-only. The party loop does not auto-resume after game start.

### Convoy security coverage
The existing F7 convoy panel reports how many registered escorts are **near** the lead car (up to 75m), **distant** (75–250m), or **unavailable** (missing driver, broken engine or farther than 250m). The policy is unit-tested. This is coverage telemetry only: **no armor, weapons, invulnerability, combat, assault missions, or physical protection** is added.

## Important limits
- A virtual TV/console/gym station does **not** create a 3D device, furniture model, collision surface or playable minigame. Ambient GTA gestures are only a preview of an interaction.
- No new interiors, castles or villas are modeled. No persistent family/home residents, house party animation set, multiplayer, remote NPC simulation, or save-game integration is implemented.
- NPC tasks, collision/pathfinding and use of F7 must be tested in a full Windows/MSVC build and a legally owned copy of GTA San Andreas. Local policy tests cannot prove the game compiles or that an NPC reaches the station.
- This is a separate **draft development PR**, not merged into master. PR #4 and #5 safety fixes are not included here; do not merge the prototype until all safety checks pass.
