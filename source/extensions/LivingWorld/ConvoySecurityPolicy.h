#pragma once

#include <cstddef>

namespace livingworld {

// The "security" prototype measures escort coverage only. It does NOT give
// armor, weapons, invulnerability or prevent a police response.
enum class EscortCondition { Close, Distant, Missing };
struct EscortSecurityReading {
    bool driverReady{};
    bool engineHealthy{};
    float distanceSquared{};
};
constexpr EscortCondition ClassifyEscort(EscortSecurityReading value) noexcept {
    if (!value.driverReady || !value.engineHealthy ||
        !(value.distanceSquared >= 0.0f) ||
        !(value.distanceSquared <= 250.0f * 250.0f)) {
        return EscortCondition::Missing;
    }
    return value.distanceSquared <= 75.0f * 75.0f
        ? EscortCondition::Close
        : EscortCondition::Distant;
}
struct ConvoySecurityReport {
    std::size_t close{};
    std::size_t distant{};
    std::size_t missing{};
    std::size_t total{};
    bool HasCoverage() const noexcept { return close > 0; }
};
} // namespace livingworld
