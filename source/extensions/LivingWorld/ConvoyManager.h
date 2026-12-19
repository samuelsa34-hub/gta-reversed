#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "TripProgress.h"
#include "ConvoySecurityPolicy.h"

class CVehicle;
class CVector;

namespace livingworld {

// Registered references to a leader and up to four escort vehicles.
// Call from the game thread only.
// This manager is intentionally non-copyable and non-movable: the game keeps
// pointers to the m_Vehicles slots (registered references).
class ConvoyManager final {
public:
    static constexpr std::size_t MaxVehicles = 5;

    ConvoyManager() = default;
    ~ConvoyManager();
    ConvoyManager(const ConvoyManager&) = delete;
    ConvoyManager& operator=(const ConvoyManager&) = delete;
    ConvoyManager(ConvoyManager&&) = delete;
    ConvoyManager& operator=(ConvoyManager&&) = delete;

    // First registered vehicle becomes the leader. The vehicle is protected from
    // being streamed out until Clear() is called.
    bool AddVehicle(CVehicle* vehicle);
    bool DriveToWaypoint(const CVector& destination, std::uint8_t cruiseSpeed = 35);
    // Re-sends the last destination to the leader and follow orders to escorts.
    bool Regroup();
    // Best-effort recovery of escorts that fall 100–1000m behind the leader.
    // Throttled to at most one check every five seconds.
    std::size_t RecoverEscorts(std::uint32_t nowMs);
    bool Hold();
    // Caller has observed a physically stopped single-car service leg after Hold().
    bool MarkStoppedServiceArrival();
    // Arrival / interruption tracking for the CJ-as-passenger trip.
    TripState UpdateTrip(bool cjSeated, bool chauffeurReady);
    // Releases every vehicle back to normal traffic.
    void Clear();

    // Call once per frame. Drops vehicles the game has destroyed and, if the
    // leader was lost during a drive, promotes the next car and re-dispatches.
    void Update();

    [[nodiscard]] bool Contains(const CVehicle* vehicle) const;
    [[nodiscard]] std::size_t GetVehicleCount() const { return m_Count; }
    [[nodiscard]] CVehicle* GetLeader() const { return m_Count ? m_Vehicles[0] : nullptr; }
    [[nodiscard]] bool IsMoving() const { return m_Moving; }
    [[nodiscard]] std::size_t GetAutoRecoveryCount() const { return m_AutoRecoveryCount; }
    [[nodiscard]] TripState GetTripState() const { return m_TripState; }
    [[nodiscard]] ConvoySecurityReport GetSecurityReport() const;

private:
    [[nodiscard]] bool CanDrive() const;
    // Returns true if the leader slot changed.
    bool RemoveLostVehicles();
    bool Dispatch();

    static constexpr float GetGap(std::size_t followerIndex) {
        return 14.0f + 8.0f * static_cast<float>(followerIndex);
    }

    std::array<CVehicle*, MaxVehicles> m_Vehicles{};
    std::array<std::uint8_t, MaxVehicles> m_OriginalCreatedBy{};
    std::array<std::uint8_t, MaxVehicles> m_OriginalCruiseSpeed{};
    std::size_t m_Count{};
    bool m_Moving{};
    std::array<float, 3> m_Destination{};
    std::uint8_t m_CruiseSpeed{35};
    TripState m_TripState{TripState::Idle};
    std::uint32_t m_LastEscortCheckMs{};
    bool m_HasEscortCheck{};
    std::size_t m_AutoRecoveryCount{};
};

} // namespace livingworld
