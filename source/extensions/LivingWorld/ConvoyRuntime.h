#pragma once

#include <cstdint>

#include "VehicleRolePolicy.h"

class CVehicle;
class CVector;

namespace livingworld {

// Small game-facing adapter for the first Living World convoy experiment.
// Callers must supply actual in-game objects and a valid destination.
class ConvoyRuntime {
public:
    static constexpr std::uint8_t MinCruiseSpeed = 8;
    static constexpr std::uint8_t MaxCruiseSpeed = 90;

    // Followers drive a little faster than the leader so they can close the gap.
    [[nodiscard]] static constexpr std::uint8_t GetFollowerCruiseSpeed(std::uint8_t leaderCruiseSpeed) noexcept {
        const auto speed = static_cast<unsigned>(leaderCruiseSpeed) * 6u / 5u;
        return static_cast<std::uint8_t>(speed > 100u ? 100u : speed);
    }

    // Classifies a live vehicle from its type and sub-type (see VehicleRolePolicy.h).
    static VehicleClass Classify(const CVehicle* vehicle) noexcept;

    static bool FollowVehicle(CVehicle* follower, CVehicle* leader, float gapMeters, std::uint8_t leaderCruiseSpeed);
    static bool DriveToWaypoint(CVehicle* vehicle, const CVector& point, std::uint8_t cruiseSpeed);
    static bool HoldVehicle(CVehicle* vehicle);

    // Marks a vehicle as a mission vehicle so the streamer does not delete it
    // while it is in the convoy. Returns the original eVehicleCreatedBy value.
    static std::uint8_t ProtectVehicle(CVehicle* vehicle);

    // Restores the original eVehicleCreatedBy value and, if an NPC is still
    // driving, sends the car back into normal traffic.
    static void ReleaseVehicle(CVehicle* vehicle, std::uint8_t originalCreatedBy, std::uint8_t originalCruiseSpeed);
};

} // namespace livingworld
