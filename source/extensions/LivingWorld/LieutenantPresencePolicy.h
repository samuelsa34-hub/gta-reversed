#pragma once

#include <cstdint>

namespace livingworld {

struct LieutenantPresenceReading {
    bool contactIsLieutenant{};
    bool recruitedFollower{};
    bool playerAlive{};
    bool actorAlive{};
    bool playerOnFoot{};
    bool actorOnFoot{};
    bool sameArea{};
    bool scriptedMission{};
    float distanceSquared{};
    float heightDifference{};
};

inline constexpr float LieutenantBindDistanceMeters = 8.0f;
inline constexpr float LieutenantBriefingDistanceMeters = 5.0f;
inline constexpr float LieutenantMaxHeightDifference = 3.0f;

// Only the currently recruited, alive, same-area, nearby game actor can be
// linked to a simulated lieutenant contact. All distances must be finite by
// comparison; NaNs naturally reject. Does not change ownership of the ped.
constexpr bool CanInteractWithLieutenant(LieutenantPresenceReading r,
                                           float radiusMeters) noexcept {
    return r.contactIsLieutenant && r.recruitedFollower
        && r.playerAlive && r.actorAlive && r.playerOnFoot && r.actorOnFoot
        && r.sameArea && !r.scriptedMission
        && radiusMeters > 0.0f
        && r.distanceSquared >= 0.0f
        && r.distanceSquared <= radiusMeters * radiusMeters
        && r.heightDifference >= -LieutenantMaxHeightDifference
        && r.heightDifference <= LieutenantMaxHeightDifference;
}

constexpr bool CanBindLieutenantActor(LieutenantPresenceReading r) noexcept {
    return CanInteractWithLieutenant(r, LieutenantBindDistanceMeters);
}

constexpr bool CanRequestLieutenantBriefing(LieutenantPresenceReading r,
                                            std::uint32_t selectedContactId,
                                            std::uint32_t boundContactId,
                                            bool boundActorIsSame) noexcept {
    return selectedContactId != 0 && selectedContactId == boundContactId
        && boundActorIsSame
        && CanInteractWithLieutenant(r, LieutenantBriefingDistanceMeters);
}

} // namespace livingworld
