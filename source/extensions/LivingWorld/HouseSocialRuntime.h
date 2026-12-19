#pragma once
#include "HouseActivityPolicy.h"
#include "HouseTaskGate.h"
#include "EntityReservations.h"
class CPed;
class CPlayerPed;
namespace livingworld {
// Opt-in native GTA task requests. The game still owns navigation, streaming
// and group AI; these requests do not create or protect any entity.
// Same checks as RequestGangHouseActivity, without issuing any task.
HouseTaskBlock CheckGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot);
// `reason` (optional) receives why the request was refused, or None on success.
// LW-024: the ped is reserved for `owner` before any task is given; refused if another
// Living World module drives it.
bool RequestGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot,
                              HouseTaskBlock* reason = nullptr,
                              reservation::Owner owner = reservation::Owner::House);
// Detached temporary house guests are validated/owned by HouseGuestManager.
bool RequestHomeGuestActivity(CPed* guest, const HouseSpot& spot, int homeArea,
                              reservation::Owner owner = reservation::Owner::Guests);
bool RequestPlayerHouseActivity(CPlayerPed* player, const HouseSpot& spot,
                                HouseTaskBlock* reason = nullptr);
}
