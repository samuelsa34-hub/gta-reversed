#pragma once
#include "HouseActivityPolicy.h"
class CPed;
class CPlayerPed;
namespace livingworld {
// Opt-in native GTA task requests. The game still owns navigation, streaming
// and group AI; these requests do not create or protect any entity.
bool RequestGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot);
bool RequestPlayerHouseActivity(CPlayerPed* player, const HouseSpot& spot);
}
