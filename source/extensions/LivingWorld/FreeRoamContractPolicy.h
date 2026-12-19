#pragma once
#include <cmath>

namespace livingworld {
struct FreeRoamPoint { float x{}, y{}, z{}; };
constexpr float FreeRoamStartRadiusMeters = 60.0f;
constexpr float FreeRoamArrivalRadiusMeters = 12.0f;

inline bool ValidFreeRoamPoint(FreeRoamPoint p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline bool CanStartFreeRoamContract(FreeRoamPoint player, FreeRoamPoint target,
                                     bool playerAlive, bool scriptedMission) noexcept {
    if (!playerAlive || scriptedMission || !ValidFreeRoamPoint(player) || !ValidFreeRoamPoint(target)) return false;
    const float dx = player.x - target.x, dy = player.y - target.y;
    const float d2 = dx * dx + dy * dy;
    return std::isfinite(d2) && d2 >= FreeRoamStartRadiusMeters * FreeRoamStartRadiusMeters
        && d2 <= 15'000.f * 15'000.f;
}
inline bool ReachedFreeRoamWaypoint(FreeRoamPoint player, FreeRoamPoint target,
                                    bool playerAlive, bool scriptedMission) noexcept {
    if (!playerAlive || scriptedMission || !ValidFreeRoamPoint(player) || !ValidFreeRoamPoint(target)) return false;
    const float dx = player.x - target.x, dy = player.y - target.y;
    const float d2 = dx * dx + dy * dy;
    // Map waypoints may not hold a terrain height: test XY only.
    return std::isfinite(d2) && d2 <= FreeRoamArrivalRadiusMeters * FreeRoamArrivalRadiusMeters;
}
} // namespace livingworld
