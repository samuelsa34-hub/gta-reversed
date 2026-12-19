# Living World — physically present lieutenant / first native briefing

## User story

CJ should be able to recruit a real GTA gang follower, assign this actor to an already-created **fictional lieutenant contact**, and ask that nearby actor for a mission briefing. This is the first step from simulated contacts toward real game actors. It does NOT spawn a new NPC or generate fully voiced dialogue.

## How to try after verified Windows compilation

1. Recruit at least one regular GTA gang follower.
2. Open F7 > Tools > Living World - Director > Contacts, create or select a fictional Lieutenant contact and invite them to a Meeting (trust >=60).
3. Stand on foot within **8 metres** of a living on-foot recruited follower, in the same game area and within three metres vertically, off scripted missions. Press **Bind closest recruited follower to selected lieutenant**.
4. Set a map waypoint at least 60 metres away. Stand within **5 metres** of the bound follower and choose **Accept selected lieutenant's meeting contract** under GPS contract.
5. The module requests an existing native **3-second CTaskSimpleChat gesture** from the bound NPC, then follows CJ's actual position as in PR #9/#10. Completing the GPS objective awards only **virtual** estate currency and updates the linked fictional contact's trust/invitation.

## Identity and cleanup

- The bound CPed is tracked using GTA Reversed's CEntity::SafeRegisterRef, which clears the pointer when the GTA engine deletes the entity.
- Binding is strictly **session-only**. The module clears the reference on release, destruction, deserialization, loss of recruited follower membership, death or beginning a scripted GTA mission.
- Only a genuine follower of CJ's group can be bound. A nearby civilian with the same model cannot pass identity checks.
- No native NPC ownership, created-by flags, tasks beyond the short chat gesture, GTA game save, money or wanted level are altered.
- This module supports one currently bound lieutenant NPC; the wider gang hierarchy/multiple independent lieutenants is future development.

## Tests and limitations

Portable tests validate contact/actor identity, proximity, level height, mission safety, group membership and numeric invalidity (NaN/Inf). Tests compile separately with C++20 warning-as-error.

This is still an experimental F7 tool. A native game build under Windows/MSVC and in-game checking of the chat task, actor cleanup and group-AI behavior are required. No claim is made that this is a complete quest-giver system or that all ten Living World projects are playable.
