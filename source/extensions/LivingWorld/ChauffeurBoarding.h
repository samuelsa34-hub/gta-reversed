#pragma once

class CPed;
class CVehicle;

namespace livingworld {

// Experimental, explicit debug-menu action only.
// Requests the normal GTA passenger-entry animation for the player;
// no teleporting, NPC spawning or task changes on the driver.
bool RequestPlayerBoardAsPassenger(CVehicle* car, CPed* player);

} // namespace livingworld
