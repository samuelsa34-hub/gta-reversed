#pragma once
#include <cstdint>
#include <cstddef>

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
        && e.homeDistanceSquared <= 110.0f * 110.0f;
}

// Large mansion parties: 12-person minimum target, hard budget 24.
constexpr std::size_t EstateGuestTarget = 12;
constexpr std::size_t MaxEstateGuests = 24;
constexpr std::size_t MaxGuestsPerStation = 3;
constexpr std::size_t GuestCapacityForStations(std::size_t stations) noexcept {
    const auto capacity = stations >= MaxEstateGuests / MaxGuestsPerStation
        ? MaxEstateGuests : stations * MaxGuestsPerStation;
    return capacity;
}
constexpr std::size_t GuestsNeeded(std::size_t current, std::size_t desired,
                                   std::size_t stations, std::size_t freePedSlots) noexcept {
    const auto maxByStations = GuestCapacityForStations(stations);
    const auto target = desired < maxByStations ? desired : maxByStations;
    if (target <= current || current >= MaxEstateGuests || freePedSlots <= 16) return 0;
    const auto room = MaxEstateGuests - current;
    const auto available = freePedSlots - 16; // Leave 16 engine ped slots free.
    const auto desiredAdd = target - current;
    return desiredAdd < room
        ? (desiredAdd < available ? desiredAdd : available)
        : (room < available ? room : available);
}

constexpr std::uint32_t MaxGuestSessionMs = 1'800'000u;

// Unsigned subtraction keeps the 30-minute deadline safe at timer wrap.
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
