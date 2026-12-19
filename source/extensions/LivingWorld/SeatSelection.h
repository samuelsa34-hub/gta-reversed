#pragma once

#include <array>
#include <cstdint>

namespace livingworld {

// GTA passenger seat indices: 0 front, 1 rear-left, 2 rear-right.
// Prefer rear seats while respecting passenger capacity and occupancy.
constexpr int ChoosePassengerSeat(std::uint32_t maxPassengers, const std::array<bool, 3>& occupied) noexcept {
    for (const int seat : {1, 2, 0}) {
        if (static_cast<std::uint32_t>(seat) < maxPassengers && !occupied[seat]) {
            return seat;
        }
    }
    return -1;
}

} // namespace livingworld
