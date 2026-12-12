#pragma once

#include <cmath>
#include <cstdint>

namespace livingworld {

// The original CCarAI method converts float -> uint8 without bounds checking.
// Reject NaN/Inf and clamp large/negative distances before conversion.
inline std::uint8_t ClampFollowDistance(float radius) noexcept {
    if (!std::isfinite(radius) || radius <= 0.0f) {
        return 0;
    }
    if (radius >= 255.0f) {
        return 255;
    }
    return static_cast<std::uint8_t>(radius);
}

} // namespace livingworld
