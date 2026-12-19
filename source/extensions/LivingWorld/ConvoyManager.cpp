#include "StdInc.h"

#include "ConvoyManager.h"
#include "ConvoyRuntime.h"
#include "EscortRecoveryPolicy.h"
#include "ConvoySecurityPolicy.h"
#include "Entity.h"
#include "ReservationHooks.h"

#include <cmath>

namespace livingworld {

ConvoyManager::~ConvoyManager() {
    Clear();
}

bool ConvoyManager::AddVehicle(CVehicle* vehicle) {
    RemoveLostVehicles();
    if (!vehicle || m_Moving || m_Count == MaxVehicles || Contains(vehicle)) {
        return false;
    }
    // Road AI only: the leader may be a car or motorbike, escorts likewise.
    // Aircraft, boats, trains and trailers would crash, beach or derail.
    const auto kind = ConvoyRuntime::Classify(vehicle);
    if (m_Count == 0 ? !CanLeadConvoy(kind) : !CanEscort(kind)) {
        return false;
    }
    // One Living World owner per vehicle (e.g. not a workshop car holding cargo).
    if (!reservation::TryReserve(vehicle, reservation::Owner::Convoy)) {
        return false;
    }

    m_OriginalCruiseSpeed[m_Count] = vehicle->m_autoPilot.m_nCruiseSpeed;
    m_OriginalCreatedBy[m_Count]   = ConvoyRuntime::ProtectVehicle(vehicle);
    m_Vehicles[m_Count]            = vehicle;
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

ConvoySecurityReport ConvoyManager::GetSecurityReport() const {
    ConvoySecurityReport report{};
    report.total = m_Count > 0 ? m_Count - 1 : 0;
    if (!m_Count || !m_Vehicles[0]) {
        report.missing = report.total;
        return report;
    }
    const auto leaderPosition = m_Vehicles[0]->GetPosition();
    for (std::size_t i = 1; i < m_Count; ++i) {
        const auto* const escort = m_Vehicles[i];
        if (!escort) {
            ++report.missing;
            continue;
        }
        const auto location = escort->GetPosition();
        const float dx = leaderPosition.x - location.x;
        const float dy = leaderPosition.y - location.y;
        switch (ClassifyEscort({
            .driverReady = escort->m_pDriver && escort->m_pDriver->IsAlive() && !escort->m_pDriver->IsPlayer(),
            .engineHealthy = !escort->vehicleFlags.bEngineBroken,
            .distanceSquared = dx * dx + dy * dy
        })) {
        case EscortCondition::Close: ++report.close; break;
        case EscortCondition::Distant: ++report.distant; break;
        case EscortCondition::Missing: ++report.missing; break;
        }
    }
    return report;
}

bool ConvoyManager::CanDrive() const {
    if (m_Count == 0) {
        return false;
    }
    for (std::size_t i = 0; i < m_Count; ++i) {
        const auto* vehicle = m_Vehicles[i];
        if (!vehicle || !vehicle->m_pDriver || vehicle->m_pDriver->IsPlayer() || !vehicle->m_pDriver->IsAlive() || vehicle->vehicleFlags.bEngineBroken) {
            return false;
        }
    }
    return true;
}

bool ConvoyManager::RemoveLostVehicles() {
    // The game nulls our registered references when a vehicle is destroyed.
    // Compact the array so a lost car does not block the convoy forever.
    const CVehicle* oldLeader = m_Count ? m_Vehicles[0] : nullptr;
    std::size_t write = 0;
    for (std::size_t read = 0; read < m_Count; ++read) {
        if (!m_Vehicles[read]) {
            continue;
        }
        if (write != read) {
            // A registered reference is tied to the slot address, so move it explicitly.
            CVehicle* vehicle = m_Vehicles[read];
            CEntity::SafeCleanUpRef(m_Vehicles[read]);
            m_Vehicles[read]  = nullptr;
            m_Vehicles[write] = vehicle;
            CEntity::SafeRegisterRef(m_Vehicles[write]);
            m_OriginalCreatedBy[write]   = m_OriginalCreatedBy[read];
            m_OriginalCruiseSpeed[write] = m_OriginalCruiseSpeed[read];
        }
        ++write;
    }
    m_Count = write;
    if (m_Count == 0) {
        m_Moving = false;
    }
    return m_Count && m_Vehicles[0] != oldLeader;
}

bool ConvoyManager::Dispatch() {
    if (!CanDrive()) {
        return false;
    }
    const CVector destination{m_Destination[0], m_Destination[1], m_Destination[2]};
    if (!ConvoyRuntime::DriveToWaypoint(m_Vehicles[0], destination, m_CruiseSpeed)) {
        return false;
    }
    for (std::size_t i = 1; i < m_Count; ++i) {
        if (!ConvoyRuntime::FollowVehicle(m_Vehicles[i], m_Vehicles[0], GetGap(i), m_CruiseSpeed)) {
            Hold(); // Best-effort stop if a follower could not be dispatched.
            return false;
        }
    }
    return true;
}

bool ConvoyManager::DriveToWaypoint(const CVector& destination, std::uint8_t cruiseSpeed) {
    RemoveLostVehicles();
    if (!std::isfinite(destination.x) || !std::isfinite(destination.y) || !std::isfinite(destination.z)) {
        return false;
    }
    m_Destination = {destination.x, destination.y, destination.z};
    m_CruiseSpeed = cruiseSpeed;
    m_Moving      = Dispatch();
    if (m_Moving) {
        m_TripState         = TripState::EnRoute;
        m_LastEscortCheckMs = 0;
        m_HasEscortCheck    = false;
        m_AutoRecoveryCount = 0;
    }
    return m_Moving;
}

bool ConvoyManager::Regroup() {
    RemoveLostVehicles();
    if (!m_Moving) {
        return false;
    }
    return Dispatch();
}

std::size_t ConvoyManager::RecoverEscorts(std::uint32_t nowMs) {
    RemoveLostVehicles();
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
        }) && ConvoyRuntime::FollowVehicle(escort, m_Vehicles[0], GetGap(i), m_CruiseSpeed)) {
            ++recovered;
        }
    }
    m_AutoRecoveryCount += recovered;
    return recovered;
}

bool ConvoyManager::Hold() {
    RemoveLostVehicles();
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

bool ConvoyManager::MarkStoppedServiceArrival() {
    RemoveLostVehicles();
    if (m_Count != 1 || m_Moving || m_TripState != TripState::Interrupted ||
        !CanDrive() || m_Vehicles[0]->m_pDriver->IsPlayer()) return false;
    m_TripState = TripState::Arrived;
    return true;
}

TripState ConvoyManager::UpdateTrip(bool cjSeated, bool chauffeurReady) {
    if (m_TripState != TripState::EnRoute) {
        return m_TripState;
    }
    RemoveLostVehicles();
    const auto* leader = GetLeader();
    if (!leader || !CanDrive()) {
        Hold();
        m_TripState = TripState::Interrupted;
        return m_TripState;
    }
    const auto position = leader->GetPosition();
    const float dx = position.x - m_Destination[0];
    const float dy = position.y - m_Destination[1];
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

void ConvoyManager::Update() {
    if (RemoveLostVehicles() && m_Moving) {
        // The leader was destroyed or streamed out: the next car takes the lead.
        m_Moving = Dispatch();
    }
}

void ConvoyManager::Clear() {
    for (std::size_t i = 0; i < m_Count; ++i) {
        if (m_Vehicles[i]) {
            ConvoyRuntime::ReleaseVehicle(m_Vehicles[i], m_OriginalCreatedBy[i], m_OriginalCruiseSpeed[i]);
            reservation::Release(m_Vehicles[i], reservation::Owner::Convoy);
        }
    }
    for (auto& vehicle : m_Vehicles) {
        CEntity::SafeCleanUpRef(vehicle);
        vehicle = nullptr;
    }
    m_OriginalCreatedBy   = {};
    m_OriginalCruiseSpeed = {};
    m_Count       = 0;
    m_Moving      = false;
    m_TripState   = TripState::Idle;
    m_Destination = {};
    m_LastEscortCheckMs = 0;
    m_HasEscortCheck    = false;
    m_AutoRecoveryCount = 0;
}

} // namespace livingworld
