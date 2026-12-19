#pragma once
#include <cstdint>

namespace livingworld {
// Validate a JSON integer before narrowing it to an 8-bit enum/32-bit count.
constexpr bool IsWorldSaveIntegerInRange(std::int64_t input, std::int64_t maximum) noexcept {
    return input >= 0 && input <= maximum;
}
} // namespace livingworld
