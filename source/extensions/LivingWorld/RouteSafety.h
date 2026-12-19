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

//! Reference-engine semantics of CTaskComplexDrivePointRoute::CreateNextSubTask
//! (master 7beed6d: `if (m_currPtIdx++ == count) return nullptr;`), with one memory
//! protection: the index is never allowed to reach the fixed array capacity.
//! Returns true when a sub-task must be created for the (new) index; that index may
//! equal `count` (the stale entry just past the route), exactly as before.
constexpr bool AdvanceRoutePointOriginal(std::uint32_t& index, std::uint32_t count,
                                         std::uint32_t capacity) noexcept {
    if (index++ == count) {
        return false;
    }
    return index < capacity;
}

//! Protection for the reference-engine read `(*m_route)[index]`: any index inside the
//! fixed array (even past `count`, as the original code does) is readable; beyond it
//! nothing may be read.
constexpr bool CanReadRouteEntry(std::uint32_t index, std::uint32_t capacity) noexcept {
    return index < capacity;
}

} // namespace livingworld
