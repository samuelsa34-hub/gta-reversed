#pragma once

namespace livingworld {

// Shared pedestrian task admission. It never revokes existing GTA tasks.
struct HouseTaskGate {
    bool safePlayer{};
    bool directorReady{};
    bool transportBusy{};
    bool reservedActor{};
    bool taskSlotsFree{};
};

constexpr bool CanRequestIntegratedHouseTask(HouseTaskGate gate) noexcept {
    return gate.safePlayer && gate.directorReady && !gate.transportBusy &&
        !gate.reservedActor && gate.taskSlotsFree;
}

} // namespace livingworld
