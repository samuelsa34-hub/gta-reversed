#pragma once

#include "HouseActivityPolicy.h"
#include <cstddef>
#include <vector>

namespace livingworld {

constexpr bool IsCommandRoom(HouseStation station) noexcept {
    return station == HouseStation::LieutenantOffice ||
           station == HouseStation::ExecutiveMeeting;
}

// Prefer planning spaces for the recruited lieutenants; route civilian visitors
// to social/leisure rooms. If the estate has no matching zones, fall back to
// all stations. No NPC model-specific or sex-specific behaviors are assumed.
inline std::size_t ChooseEstateStationIndex(const std::vector<HouseSpot>& spots,
                                            bool lieutenant, std::size_t ordinal) noexcept {
    if (spots.empty()) return 0;
    std::size_t eligible = 0;
    for (const auto& spot : spots) {
        if (IsCommandRoom(spot.type) == lieutenant) ++eligible;
    }
    if (!eligible) return ordinal % spots.size();

    const auto selected = ordinal % eligible;
    std::size_t seen = 0;
    for (std::size_t i = 0; i < spots.size(); ++i) {
        if (IsCommandRoom(spots[i].type) == lieutenant) {
            if (seen == selected) return i;
            ++seen;
        }
    }
    return ordinal % spots.size();
}

} // namespace livingworld
