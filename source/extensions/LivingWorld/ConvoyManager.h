#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include "TripProgress.h"

class CVehicle;
class CVector;

namespace livingworld {

// Registered references to a leader and up to four escort vehicles.
// Call from the game thread only; no gameplay input is wired to it yet.
// This manager is intentionally non-copyable and non-movable.
class ConvoyManager final {
public:
    static constexpr std::size_t MaxVehicles = 5;

    ConvoyManager() = default;
    ~ConvoyManager();
    ConvoyManager(const ConvoyManager&) = delete;
    ConvoyManager& operator=(const ConvoyManager&) = delete;
    ConvoyManager(ConvoyManager&&) = delete;
    ConvoyManager& operator=(ConvoyManager&&) = delete;

    // First registered vehicle becomes the leader. Assign NPC drivers before dispatch.
    bool AddVehicle(CVehicle* vehicle);
    bool DriveToWaypoint(const CVector& destination, std::uint8_t cruiseSpeed = 35);
    bool Regroup();
    // Best-effort recovery of escorts that fall 100–1000m behind the leader.
    // Throttled to at most one check every five seconds.
    std::size_t RecoverEscorts(std::uint32_t nowMs);
    bool Hold();
    TripState UpdateTrip(bool cjSeated, bool chauffeurReady);
    void Clear();

    [[nodiscard]] bool Contains(const CVehicle* vehicle) const;
    [[nodiscard]] std::size_t GetVehicleCount() const { return m_Count; }
    [[nodiscard]] CVehicle* GetLeader() const { return m_Count ? m_Vehicles[0] : nullptr; }
    [[nodiscard]] bool IsMoving() const { return m_Moving; }
    [[nodiscard]] std::size_t GetAutoRecoveryCount() const { return m_AutoRecoveryCount; }
    [[nodiscard]] TripState GetTripState() const { return m_TripState; }

private:
    [[nodiscard]] bool CanDrive() const;
    static constexpr float GetGap(std::size_t followerIndex) {
        return 14.0f + 8.0f * static_cast<float>(followerIndex);
    }

    std::array<CVehicle*, MaxVehicles> m_Vehicles{};
    std::size_t m_Count{};
    bool m_Moving{};
    TripState m_TripState{TripState::Idle};
    std::array<float, 3> m_TripDestination{};
    std::uint32_t m_LastEscortCheckMs{};
    bool m_HasEscortCheck{};
    std::size_t m_AutoRecoveryCount{};
};

} // namespace livingworld
