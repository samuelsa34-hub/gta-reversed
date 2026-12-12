#include "StdInc.h"

#include "ConvoyRuntime.h"
#include "CarAI.h"

#include <cmath>

namespace livingworld {

bool ConvoyRuntime::FollowVehicle(CVehicle* follower, CVehicle* leader, float gapMeters) {
    if (!follower || !leader || follower == leader || !follower->m_pDriver || follower->vehicleFlags.bEngineBroken) {
        return false;
    }
    CCarAI::TellCarToFollowOtherCar(follower, leader, gapMeters);
    return true;
}

bool ConvoyRuntime::DriveToWaypoint(CVehicle* vehicle, const CVector& point, unsigned char cruiseSpeed) {
    if (!vehicle || !vehicle->m_pDriver || vehicle->vehicleFlags.bEngineBroken) {
        return false;
    }
    if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) {
        return false;
    }

    vehicle->m_autoPilot.SetCruiseSpeed(std::clamp(cruiseSpeed, static_cast<unsigned char>(8), static_cast<unsigned char>(90)));
    CCarAI::GetCarToGoToCoors(vehicle, point, DRIVING_STYLE_STOP_FOR_CARS, false);
    return true;
}

bool ConvoyRuntime::HoldVehicle(CVehicle* vehicle) {
    if (!vehicle || !vehicle->m_pDriver) {
        return false;
    }
    vehicle->m_autoPilot.SetCarMission(MISSION_NONE);
    vehicle->m_autoPilot.SetCruiseSpeed(0);
    return true;
}

} // namespace livingworld
