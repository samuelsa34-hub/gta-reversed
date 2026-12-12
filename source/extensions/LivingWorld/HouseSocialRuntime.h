#pragma once
#include "HouseActivityPolicy.h"
#include "HouseTaskGate.h"
class CPed;
class CPlayerPed;
namespace livingworld {
// Opt-in native GTA task requests. The game still owns navigation, streaming
// and group AI; these requests do not create or protect any entity.
// Same checks as RequestGangHouseActivity, without issuing any task.
HouseTaskBlock CheckGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot);
// `reason` (optional) receives why the request was refused, or None on success.
bool RequestGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot,
                              HouseTaskBlock* reason = nullptr);
// Detached temporary house guests are validated/owned by HouseGuestManager.
bool RequestHomeGuestActivity(CPed* guest, const HouseSpot& spot, int homeArea);
bool RequestPlayerHouseActivity(CPlayerPed* player, const HouseSpot& spot,
                                HouseTaskBlock* reason = nullptr);
}
