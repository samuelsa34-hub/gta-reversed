#include "StdInc.h"

#include "ConvoyRuntime.h"
#include "FollowSafety.h"
#include "CarAI.h"
#include "CarCtrl.h"

#include <algorithm>
#include <cmath>

namespace livingworld {

namespace {

bool HasNpcDriver(const CVehicle* vehicle) {
    return vehicle && vehicle->m_pDriver && !vehicle->m_pDriver->IsPlayer() && vehicle->m_pDriver->IsAlive();
}

std::uint8_t ClampCruiseSpeed(std::uint8_t speed) {
    return std::clamp(speed, ConvoyRuntime::MinCruiseSpeed, ConvoyRuntime::MaxCruiseSpeed);
}

} // namespace

VehicleClass ConvoyRuntime::Classify(const CVehicle* vehicle) noexcept {
    if (!vehicle) return VehicleClass::Unknown;
    return ClassifyVehicleType(static_cast<int>(vehicle->m_nVehicleType),
                               static_cast<int>(vehicle->m_nVehicleSubType));
}

bool ConvoyRuntime::FollowVehicle(CVehicle* follower, CVehicle* leader, float gapMeters, std::uint8_t leaderCruiseSpeed) {
    if (!follower || !leader || follower == leader || !HasNpcDriver(follower) || follower->vehicleFlags.bEngineBroken
        || !CanEscort(Classify(follower))) {
        return false;
    }
    // Living World's own safety, independent of the opt-in native fix (NativeFixes.h):
    // release the previous target's registered reference before the native call
    // re-registers one, and pass an already clamped follow distance.
    CEntity::SafeCleanUpRef(follower->m_autoPilot.m_TargetEntity);
    CCarAI::TellCarToFollowOtherCar(follower, leader, static_cast<float>(ClampFollowDistance(gapMeters)));
    // TellCarToFollowOtherCar keeps the follower's ambient cruise speed (often ~10-20),
    // so without this the leader quickly leaves the escorts behind.
    follower->m_autoPilot.SetCruiseSpeed(GetFollowerCruiseSpeed(ClampCruiseSpeed(leaderCruiseSpeed)));
    return true;
}

bool ConvoyRuntime::DriveToWaypoint(CVehicle* vehicle, const CVector& point, std::uint8_t cruiseSpeed) {
    if (!HasNpcDriver(vehicle) || vehicle->vehicleFlags.bEngineBroken || !CanLeadConvoy(Classify(vehicle))) {
        return false;
    }
    if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) {
        return false;
    }

    vehicle->m_autoPilot.SetCruiseSpeed(ClampCruiseSpeed(cruiseSpeed));
    CCarAI::GetCarToGoToCoors(vehicle, point, DRIVING_STYLE_STOP_FOR_CARS, false);
    return true;
}

bool ConvoyRuntime::HoldVehicle(CVehicle* vehicle) {
    if (!HasNpcDriver(vehicle)) {
        return false;
    }
    // Same pattern the game uses to stop a car in place (see CCarAI::UpdateCarAI).
    vehicle->m_autoPilot.SetCarMission(MISSION_NONE);
    vehicle->m_autoPilot.SetCruiseSpeed(0);
    return true;
}

std::uint8_t ConvoyRuntime::ProtectVehicle(CVehicle* vehicle) {
    if (!vehicle) {
        return 0;
    }
    const auto original = static_cast<std::uint8_t>(vehicle->GetCreatedBy());
    if (!vehicle->IsMissionVehicle()) {
        vehicle->SetVehicleCreatedBy(MISSION_VEHICLE); // Also keeps CCarCtrl car counts consistent.
    }
    return original;
}

void ConvoyRuntime::ReleaseVehicle(CVehicle* vehicle, std::uint8_t originalCreatedBy, std::uint8_t originalCruiseSpeed) {
    if (!vehicle) {
        return;
    }
    if (originalCreatedBy != 0 && vehicle->GetCreatedBy() != static_cast<eVehicleCreatedBy>(originalCreatedBy)) {
        vehicle->SetVehicleCreatedBy(static_cast<eVehicleCreatedBy>(originalCreatedBy));
    }
    if (!HasNpcDriver(vehicle)) {
        return; // Empty or taken over by the player: leave it alone.
    }
    CCarCtrl::JoinCarWithRoadSystem(vehicle);
    vehicle->m_autoPilot.SetCarMission(MISSION_CRUISE);
    vehicle->m_autoPilot.SetCruiseSpeed(originalCruiseSpeed ? originalCruiseSpeed : 10);
}

} // namespace livingworld
