#pragma once

#include <cstdint>

namespace livingworld {

// A GTA point route with N entries has valid indices [0, N).
constexpr bool HasRoutePoint(std::uint32_t index, std::uint32_t count) noexcept {
    return index < count;
}

// Move to the next existing point; never produce an out-of-bounds index.
// A completed route uses the one-past-last sentinel index == count.
constexpr bool AdvanceRoutePoint(std::uint32_t& index, std::uint32_t count) noexcept {
    if (count == 0 || index >= count - 1) {
        index = count;
        return false;
    }
    ++index;
    return true;
}

} // namespace livingworld
