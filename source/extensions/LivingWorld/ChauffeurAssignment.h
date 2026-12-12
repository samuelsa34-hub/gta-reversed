#pragma once

class CPed;
class CPlayerPed;
class CVehicle;

namespace livingworld {

// Explicit developer-tool action using an already recruited CJ group follower.
// Does not create NPCs/cars and does not guarantee completion of the task.
bool RequestFollowerAsDriver(CVehicle* car, CPed* follower, CPlayerPed* player);

} // namespace livingworld
