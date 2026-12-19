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

//! Reference-engine conversion `(uint8)radius` as compiled for x86 (cvttss2si to a
//! 32-bit integer, then the low byte), written without the C++ undefined behaviour
//! of an out-of-range float-to-integer cast. Non-finite or out-of-range values give
//! the x86 "integer indefinite" 0x80000000, whose low byte is 0.
inline std::uint8_t OriginalFollowDistance(float radius) noexcept {
    if (!std::isfinite(radius) || radius >= 2147483648.0f || radius < -2147483648.0f) {
        return 0;
    }
    return static_cast<std::uint8_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(radius)) & 0xFFu);
}

} // namespace livingworld
