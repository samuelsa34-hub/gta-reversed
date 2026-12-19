#pragma once

namespace livingworld {

// Shared pedestrian task admission. It never revokes existing GTA tasks.
struct HouseTaskGate {
    bool safePlayer{};
    bool directorReady{};   // false only while an HQ meeting is running
    bool transportBusy{};   // a convoy/chauffeur trip is actually in progress
    bool reservedActor{};   // the ped is being driven by an enabled routine
    bool taskSlotsFree{};
};

// Why a request was refused, in the order the checks are evaluated, so the
// F7 tools can tell the player what to do instead of failing silently.
enum class HouseTaskBlock {
    None,
    PlayerUnsafe,
    MeetingActive,
    TransportActive,
    ReservedActor,
    ActorBusy,
    NotEligible  // per-ped checks: not a follower, in a car, other floor, too far
};

constexpr HouseTaskBlock ClassifyIntegratedHouseTask(HouseTaskGate gate) noexcept {
    if (!gate.safePlayer) return HouseTaskBlock::PlayerUnsafe;
    if (!gate.directorReady) return HouseTaskBlock::MeetingActive;
    if (gate.transportBusy) return HouseTaskBlock::TransportActive;
    if (gate.reservedActor) return HouseTaskBlock::ReservedActor;
    if (!gate.taskSlotsFree) return HouseTaskBlock::ActorBusy;
    return HouseTaskBlock::None;
}

constexpr bool CanRequestIntegratedHouseTask(HouseTaskGate gate) noexcept {
    return ClassifyIntegratedHouseTask(gate) == HouseTaskBlock::None;
}

constexpr const char* HouseTaskBlockMessage(HouseTaskBlock block) noexcept {
    switch (block) {
    case HouseTaskBlock::None: return "";
    case HouseTaskBlock::PlayerUnsafe:
        return "CJ must be on foot, off missions and without a wanted level.";
    case HouseTaskBlock::MeetingActive:
        return "An HQ meeting is running: finish or cancel it in Director first.";
    case HouseTaskBlock::TransportActive:
        return "A convoy or chauffeur trip is in progress: wait for arrival or stop it.";
    case HouseTaskBlock::ReservedActor:
        return "These followers are used by enabled HQ/staff routines: turn the routines off in Director.";
    case HouseTaskBlock::ActorBusy:
        return "Followers are busy (walking, fighting or reacting): try again in a few seconds.";
    case HouseTaskBlock::NotEligible:
        return "No recruited follower on foot within 45m of a station, on the same floor.";
    }
    return "Unknown reason.";
}

} // namespace livingworld
