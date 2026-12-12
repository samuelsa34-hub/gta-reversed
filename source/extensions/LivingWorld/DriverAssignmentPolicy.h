#pragma once

namespace livingworld {

struct DriverAssignmentEligibility {
    bool automobile{};
    bool empty{};
    bool stopped{};
    bool healthy{};
    bool recruitedFollower{};
    bool followerAvailable{};
    bool playerOnFoot{};
    bool missionActive{};
    float carToPlayerDistSq{};
    float followerToCarDistSq{};
};

// Pure selection guard: 25m from CJ, 30m from the recruited group follower.
// Squared distances must be finite/nonnegative; NaN fails these comparisons.
constexpr bool CanRequestDriverAssignment(const DriverAssignmentEligibility& e) noexcept {
    return e.automobile && e.empty && e.stopped && e.healthy
        && e.recruitedFollower && e.followerAvailable && e.playerOnFoot && !e.missionActive
        && e.carToPlayerDistSq >= 0.0f && e.carToPlayerDistSq <= 25.0f * 25.0f
        && e.followerToCarDistSq >= 0.0f && e.followerToCarDistSq <= 30.0f * 30.0f;
}

} // namespace livingworld
