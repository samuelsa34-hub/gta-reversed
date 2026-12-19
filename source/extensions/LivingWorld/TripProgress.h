#pragma once
#include <cstdint>
#include <limits>
namespace livingworld {
enum class TripState : std::uint8_t { Idle, EnRoute, Arrived, Interrupted };
struct TripReading { bool cjSeated{}; bool chauffeurReady{}; float distanceSquared{}; };
constexpr TripState EvaluateTrip(TripReading r) noexcept {
    if (!r.cjSeated || !r.chauffeurReady || !(r.distanceSquared >= 0.0f && r.distanceSquared <= std::numeric_limits<float>::max())) return TripState::Interrupted;
    if (r.distanceSquared >= 0.0f && r.distanceSquared <= 144.0f) return TripState::Arrived;
    return TripState::EnRoute;
}
constexpr const char* TripStateLabel(TripState state) noexcept {
    switch (state) {
    case TripState::Idle: return "idle";
    case TripState::EnRoute: return "en route";
    case TripState::Arrived: return "arrived";
    case TripState::Interrupted: return "interrupted";
    }
    return "unknown";
}
}
