#pragma once
#include <cmath>
#include <cstdint>

namespace livingworld {

struct ServicePoint { float x{}, y{}, z{}; };
enum class ServiceKind { Pickup, GarageReturn };
enum class ServiceState { Idle, Driving, Stopping, Ready, Interrupted, TimedOut };
enum class ServiceAction { None, Hold, ConfirmStopped, Abort };

inline bool ServiceNear(ServicePoint a, ServicePoint b, float radius, float height) noexcept {
    if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z) ||
        !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z)) return false;
    const float dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy <= radius * radius && std::fabs(a.z - b.z) <= height;
}

class ChauffeurService final {
public:
    static constexpr std::uint32_t DeadlineMs = 180'000u;
    bool Active() const noexcept { return m_State == ServiceState::Driving || m_State == ServiceState::Stopping; }
    ServiceState State() const noexcept { return m_State; }
    ServiceKind Kind() const noexcept { return m_Kind; }
    ServicePoint Target() const noexcept { return m_Target; }
    bool Start(ServiceKind kind, ServicePoint target, ServicePoint car, ServicePoint cj,
               std::uint32_t now, bool safe) noexcept {
        if (Active() || !safe || (kind != ServiceKind::Pickup && kind != ServiceKind::GarageReturn) ||
            !ServiceNear(car, target, 300.f, 25.f)) return false;
        if (kind == ServiceKind::Pickup && !ServiceNear(cj, target, 6.f, 2.f)) return false;
        if (kind == ServiceKind::GarageReturn && !ServiceNear(cj, car, 12.f, 2.f)) return false;
        m_Kind = kind; m_Target = target; m_Start = now; m_State = ServiceState::Driving;
        return true;
    }
    ServiceAction Observe(std::uint32_t now, bool safe, bool driving, bool parked,
                          ServicePoint car, ServicePoint cj) noexcept {
        if (!Active()) return ServiceAction::None;
        if (!safe || (m_Kind == ServiceKind::Pickup && !ServiceNear(cj, m_Target, 6.f, 2.f))) {
            m_State = ServiceState::Interrupted; return ServiceAction::Abort;
        }
        if (now - m_Start >= DeadlineMs) { m_State = ServiceState::TimedOut; return ServiceAction::Abort; }
        const bool atTarget = ServiceNear(car, m_Target, 6.f, 2.f);
        if (m_State == ServiceState::Driving) {
            if (!driving) { m_State = ServiceState::Interrupted; return ServiceAction::Abort; }
            return atTarget ? ServiceAction::Hold : ServiceAction::None;
        }
        if (!atTarget || driving) { m_State = ServiceState::Interrupted; return ServiceAction::Abort; }
        return parked ? ServiceAction::ConfirmStopped : ServiceAction::None;
    }
    bool AcknowledgeHold(bool success) noexcept {
        if (m_State != ServiceState::Driving) return false;
        m_State = success ? ServiceState::Stopping : ServiceState::Interrupted;
        return success;
    }
    bool AcknowledgeStopped(bool success) noexcept {
        if (m_State != ServiceState::Stopping) return false;
        m_State = success ? ServiceState::Ready : ServiceState::Interrupted;
        return success;
    }
    bool Cancel() noexcept {
        if (!Active()) return false;
        m_State = ServiceState::Interrupted; return true;
    }
private:
    ServiceKind m_Kind{ServiceKind::Pickup};
    ServiceState m_State{ServiceState::Idle};
    ServicePoint m_Target{};
    std::uint32_t m_Start{};
};

// Only value state crosses the two debug modules. No native references here.
struct ChauffeurServiceBridge {
    ChauffeurService service{};
    bool directorBusy{true};
    // True while a convoy trip is actually running (moving or en route). A car
    // that is merely registered or parked no longer blocks pedestrian routines.
    // Starts true until the convoy module publishes its first state.
    bool convoyActive{true};
    // Separate, conservative reservation gate for physical garage controls and
    // virtual vehicle trades. Parked convoy cars must not be modified by them.
    bool convoyRegistered{true};

    constexpr void PublishConvoyState(bool registered, bool active) noexcept {
        convoyActive = active;
        convoyRegistered = registered || active;
    }
};
inline ChauffeurServiceBridge& SharedChauffeurService() noexcept {
    static ChauffeurServiceBridge bridge;
    return bridge;
}

inline const char* ServiceStateLabel(ServiceState s) noexcept {
    switch (s) {
    case ServiceState::Idle: return "Idle";
    case ServiceState::Driving: return "Driving to marked point";
    case ServiceState::Stopping: return "Waiting for actual stop";
    case ServiceState::Ready: return "Stopped at destination";
    case ServiceState::Interrupted: return "Interrupted";
    case ServiceState::TimedOut: return "Timed out";
    }
    return "Unknown";
}

} // namespace livingworld
