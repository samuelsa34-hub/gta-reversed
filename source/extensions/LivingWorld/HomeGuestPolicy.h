#pragma once
#include <cstdint>

namespace livingworld {

struct GuestEligibility {
    bool recruited{};
    bool alive{};
    bool onFoot{};
    bool ordinaryPed{};
    bool sameArea{};
    bool missionActive{};
    float homeDistanceSquared{};
};

// Explicit, temporary house guests; never seize existing mission NPCs.
constexpr bool CanHostGuest(GuestEligibility e) noexcept {
    return e.recruited && e.alive && e.onFoot && e.ordinaryPed
        && e.sameArea && !e.missionActive
        && e.homeDistanceSquared >= 0.0f
        && e.homeDistanceSquared <= 30.0f * 30.0f;
}

constexpr std::uint32_t MaxGuestSessionMs = 180'000u;

// Unsigned subtraction keeps the 3-minute deadline safe at timer wrap.
constexpr bool GuestSessionExpired(std::uint32_t now, std::uint32_t started) noexcept {
    return static_cast<std::uint32_t>(now - started) >= MaxGuestSessionMs;
}

struct PhysicalObjectInteraction {
    bool playerOnFoot{};
    bool missionActive{};
    bool sameArea{};
    bool boundObjectPresent{};
    bool matchingStation{};
    float playerDistanceSquared{};
    float stationDistanceSquared{};
    float heightDifference{};
};

// Object must still be physically present, near CJ and near its station.
// The action remains an ambient animation; no object behavior is faked.
constexpr bool CanUsePhysicalHouseObject(PhysicalObjectInteraction e) noexcept {
    return e.playerOnFoot && !e.missionActive && e.sameArea
        && e.boundObjectPresent && e.matchingStation
        && e.playerDistanceSquared >= 0.0f && e.playerDistanceSquared <= 3.0f * 3.0f
        && e.stationDistanceSquared >= 0.0f && e.stationDistanceSquared <= 3.0f * 3.0f
        && e.heightDifference >= -2.0f && e.heightDifference <= 2.0f;
}
} // namespace livingworld
