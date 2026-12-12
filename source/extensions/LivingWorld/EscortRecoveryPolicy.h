#pragma once

#include <cstdint>

namespace livingworld {

struct EscortRecoveryReading {
    float distanceSquared{};
    bool driverPresent{};
    bool engineHealthy{};
};

// Recovery is deliberately bounded: never teleport or seize a distant car.
constexpr bool ShouldRecoverEscort(EscortRecoveryReading reading) noexcept {
    return reading.driverPresent && reading.engineHealthy
        && reading.distanceSquared >= 100.0f * 100.0f
        && reading.distanceSquared <= 1000.0f * 1000.0f;
}

// Unsigned subtraction keeps cooldown valid across a 32-bit clock wrap.
constexpr bool EscortRecoveryDue(std::uint32_t nowMs, std::uint32_t lastMs, bool hasChecked) noexcept {
    return !hasChecked || static_cast<std::uint32_t>(nowMs - lastMs) >= 5000u;
}

} // namespace livingworld
