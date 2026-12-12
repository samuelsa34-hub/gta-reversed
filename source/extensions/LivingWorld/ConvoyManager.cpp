#include "StdInc.h"

#include "ConvoyManager.h"
#include "ConvoyRuntime.h"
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
}

} // namespace livingworld
