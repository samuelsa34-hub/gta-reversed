#pragma once

class CVehicle;
struct CVector;

namespace livingworld {

// Small game-facing adapter for the first Living World convoy experiment.
// Methods are not wired to a gameplay menu yet; callers must supply
// actual in-game objects and a valid destination.
class ConvoyRuntime {
public:
    static bool FollowVehicle(CVehicle* follower, CVehicle* leader, float gapMeters);
    static bool DriveToWaypoint(CVehicle* vehicle, const CVector& point, unsigned char cruiseSpeed);
    static bool HoldVehicle(CVehicle* vehicle);
};

} // namespace livingworld
