#include "StdInc.h"

#include "ConvoyManager.h"
#include "ConvoyRuntime.h"
#include "EscortRecoveryPolicy.h"
#include "Entity.h"

#include <cmath>

namespace livingworld {

ConvoyManager::~ConvoyManager() {
    Clear();
}

bool ConvoyManager::AddVehicle(CVehicle* vehicle) {
    if (!vehicle || m_Moving || m_Count == MaxVehicles) {
        return false;
    }
    for (std::size_t i = 0; i < m_Count; ++i) {
        if (m_Vehicles[i] == vehicle) {
            return false;
        }
    }

    m_Vehicles[m_Count] = vehicle;
    CEntity::SafeRegisterRef(m_Vehicles[m_Count]);
    ++m_Count;
    return true;
}

bool ConvoyManager::Contains(const CVehicle* vehicle) const {
    if (!vehicle) {
        return false;
    }
    for (std::size_t i = 0; i < m_Count; ++i) {
        if (m_Vehicles[i] == vehicle) {
            return true;
        }
    }
    return false;
}

bool ConvoyManager::CanDrive() const {
    if (m_Count == 0) {
        return false;
    }
    for (std::size_t i = 0; i < m_Count; ++i) {
        const auto* vehicle = m_Vehicles[i];
        if (!vehicle || !vehicle->m_pDriver || vehicle->vehicleFlags.bEngineBroken) {
            return false;
        }
    }
    return true;
}

bool ConvoyManager::DriveToWaypoint(const CVector& destination, std::uint8_t cruiseSpeed) {
    if (!CanDrive() || !std::isfinite(destination.x) || !std::isfinite(destination.y) || !std::isfinite(destination.z)) {
        return false;
    }
    if (!ConvoyRuntime::DriveToWaypoint(m_Vehicles[0], destination, cruiseSpeed)) {
        return false;
    }
    for (std::size_t i = 1; i < m_Count; ++i) {
        if (!ConvoyRuntime::FollowVehicle(m_Vehicles[i], m_Vehicles[0], GetGap(i))) {
            Hold(); // Best-effort stop if a follower could not be dispatched.
            return false;
        }
    }
    m_TripDestination = {destination.x, destination.y, destination.z};
    m_TripState = TripState::EnRoute;
    m_LastEscortCheckMs = 0;
    m_HasEscortCheck = false;
    m_AutoRecoveryCount = 0;
    m_Moving = true;
    return true;
}

bool ConvoyManager::Regroup() {
    if (!m_Moving || !CanDrive()) {
        return false;
    }
    for (std::size_t i = 1; i < m_Count; ++i) {
        if (!ConvoyRuntime::FollowVehicle(m_Vehicles[i], m_Vehicles[0], GetGap(i))) {
            return false;
        }
    }
    return true;
}

std::size_t ConvoyManager::RecoverEscorts(std::uint32_t nowMs) {
    if (!m_Moving || m_TripState != TripState::EnRoute || m_Count < 2 || !CanDrive()
        || !EscortRecoveryDue(nowMs, m_LastEscortCheckMs, m_HasEscortCheck)) {
        return 0;
    }
    m_LastEscortCheckMs = nowMs;
    m_HasEscortCheck = true;

    const auto leaderPosition = m_Vehicles[0]->GetPosition();
    std::size_t recovered = 0;
    for (std::size_t i = 1; i < m_Count; ++i) {
        auto* const escort = m_Vehicles[i];
        const auto position = escort->GetPosition();
        const float dx = leaderPosition.x - position.x;
        const float dy = leaderPosition.y - position.y;
        if (ShouldRecoverEscort({
            .distanceSquared = dx * dx + dy * dy,
            .driverPresent = escort->m_pDriver != nullptr,
            .engineHealthy = !escort->vehicleFlags.bEngineBroken
        }) && ConvoyRuntime::FollowVehicle(escort, m_Vehicles[0], GetGap(i))) {
            ++recovered;
        }
    }
    m_AutoRecoveryCount += recovered;
    return recovered;
}

TripState ConvoyManager::UpdateTrip(bool cjSeated, bool chauffeurReady) {
    if (m_TripState != TripState::EnRoute) {
        return m_TripState;
    }
    const auto* leader = GetLeader();
    if (!leader || !CanDrive()) {
        Hold();
        m_TripState = TripState::Interrupted;
        return m_TripState;
    }
    const auto position = leader->GetPosition();
    const float dx = position.x - m_TripDestination[0];
    const float dy = position.y - m_TripDestination[1];
    const auto status = EvaluateTrip(TripReading{
        .cjSeated = cjSeated,
        .chauffeurReady = chauffeurReady,
        .distanceSquared = dx * dx + dy * dy
    });
    if (status != TripState::EnRoute) {
        Hold();
        m_TripState = status;
    }
    return m_TripState;
}

bool ConvoyManager::Hold() {
    if (m_Count == 0) {
        return false;
    }
    bool allHeld = true;
    for (std::size_t i = 0; i < m_Count; ++i) {
        if (!ConvoyRuntime::HoldVehicle(m_Vehicles[i])) {
            allHeld = false;
        }
    }
    m_Moving = false;
    if (m_TripState == TripState::EnRoute) {
        m_TripState = TripState::Interrupted;
    }
    return allHeld;
}

void ConvoyManager::Clear() {
    if (m_Moving) {
        Hold();
    }
    for (auto& vehicle : m_Vehicles) {
        CEntity::SafeCleanUpRef(vehicle);
        vehicle = nullptr;
    }
    m_Count = 0;
    m_Moving = false;
    m_TripState = TripState::Idle;
    m_TripDestination = {};
    m_LastEscortCheckMs = 0;
    m_HasEscortCheck = false;
    m_AutoRecoveryCount = 0;
}

} // namespace livingworld
