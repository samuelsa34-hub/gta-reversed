#pragma once
#include <cmath>
#include <cstdint>

namespace livingworld {

enum class HqConvoyOrderState { Idle, Pending, Dispatched, Arrived, Interrupted, Cancelled, Expired };
struct HqConvoyDestination { float x{}, y{}, z{}; };

// Game-thread-only, value-only bridge. The existing ConvoyManager owns all native references.
class HqConvoyOrder final {
public:
    static constexpr std::uint32_t LifetimeMs = 300'000u;
    HqConvoyOrderState State() const noexcept { return m_State; }
    std::uint32_t Issuer() const noexcept { return m_Issuer; }
    HqConvoyDestination Destination() const noexcept { return m_Destination; }
    std::uint8_t Speed() const noexcept { return m_Speed; }
    bool Pending() const noexcept { return m_State == HqConvoyOrderState::Pending; }
    bool Dispatched() const noexcept { return m_State == HqConvoyOrderState::Dispatched; }
    bool Prepare(std::uint32_t issuer, HqConvoyDestination destination, int speed,
                 std::uint32_t now, bool authorized) noexcept {
        if (Pending() || Dispatched() || !authorized || !issuer || speed < 8 || speed > 90 ||
            !std::isfinite(destination.x) || !std::isfinite(destination.y) ||
            !std::isfinite(destination.z)) return false;
        m_Issuer = issuer;
        m_Destination = destination;
        m_Speed = static_cast<std::uint8_t>(speed);
        m_Started = now;
        m_State = HqConvoyOrderState::Pending;
        return true;
    }
    void Tick(std::uint32_t now) noexcept {
        if (Pending() && now - m_Started >= LifetimeMs) m_State = HqConvoyOrderState::Expired;
    }
    bool CanDispatch(std::uint32_t now, bool ready) noexcept {
        Tick(now);
        return Pending() && ready;
    }
    bool MarkDispatched(std::uint32_t now, bool ready) noexcept {
        if (!CanDispatch(now, ready)) return false;
        m_State = HqConvoyOrderState::Dispatched;
        return true;
    }
    bool Cancel() noexcept {
        if (!Pending()) return false;
        m_State = HqConvoyOrderState::Cancelled;
        return true;
    }
    bool Finish(bool arrived) noexcept {
        if (!Dispatched()) return false;
        m_State = arrived ? HqConvoyOrderState::Arrived : HqConvoyOrderState::Interrupted;
        return true;
    }
private:
    HqConvoyOrderState m_State{HqConvoyOrderState::Idle};
    std::uint32_t m_Issuer{}, m_Started{};
    HqConvoyDestination m_Destination{};
    std::uint8_t m_Speed{};
};

inline HqConvoyOrder& SharedHqConvoyOrder() noexcept {
    static HqConvoyOrder order;
    return order;
}

inline const char* HqConvoyOrderLabel(HqConvoyOrderState state) noexcept {
    switch (state) {
    case HqConvoyOrderState::Idle: return "No order";
    case HqConvoyOrderState::Pending: return "Awaiting CJ confirmation";
    case HqConvoyOrderState::Dispatched: return "Dispatched";
    case HqConvoyOrderState::Arrived: return "Arrived";
    case HqConvoyOrderState::Interrupted: return "Interrupted";
    case HqConvoyOrderState::Cancelled: return "Cancelled";
    case HqConvoyOrderState::Expired: return "Expired";
    }
    return "Unknown";
}

} // namespace livingworld
