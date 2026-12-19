# Living World — large estate / mansion scope (design and first code)

User requirement: **at least 12 simultaneous guests**, up to **24 NPC guest slots**, not a 3-person house. The built-in GTA gang follower group is capped near seven, so a separate controlled invited-guest population is necessary.

## Room and activity station types
The station metadata system has **48 positions** across a nominal 120m radius and up to 25m height difference: pool, sun loungers, ball games, barbecue, dining, bedroom, sofa, private cinema, gaming/PlayStation, music, fitness, office for lieutenants, meetings, garage/car showroom, garden/terrace, kitchen, lounge, spa/sauna, pet play, guest suite, and private adult suite.

Existing GTA ambient tasks provide only a generic chat/look-about/stand visual **placeholder**. They do not operate an actual PS5, swimming physics, movies, gym models, pets, cooking objects, sleeping beds or private adult encounters. The last category is a room marker only and contains no explicit animations or transactions.

The **30-minute** session duration and guest budget are intended as defensive prototype bounds: guest actors are not serialized into permanent game saves. A room station accommodates at most three guest slots; 4 stations are needed to attempt 12 guests, 8 stations for 24.

Next implementation: spawn only valid ordinary built-in GTA NPCs into marked reachable house zones and track their original creation type with safe references; keep recruited lieutenants separate. No teleportation of third-party NPCs, forced sexual actions, or interference with scripted missions.

## Assignment policy

New `EstateAssignmentPolicy.h` distinguishes the gang chain of command from party civilians: recruited lieutenants prefer `LieutenantOffice` or `ExecutiveMeeting`, and the other visitors prefer leisure rooms (pool, barbecue, cinema, gaming, garden). When one category has no stations, it falls back to the available spaces. This is native task routing only, **not** a complex management AI or guaranteed avoidance of crowding. The pure behavior is covered by the `EstateAssignmentTests` suite.
