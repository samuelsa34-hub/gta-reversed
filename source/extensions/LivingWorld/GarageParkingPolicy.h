#pragma once
namespace livingworld {
// Identity must be checked against a safely registered live vehicle pointer
// owned by the current debug session. Model match alone is insufficient.
struct ParkingReading {
    bool missionActive{};
    bool carAvailable{};
    bool carStopped{};
    bool matchingModel{};
    bool sameRegisteredVehicle{};
};
constexpr bool CanRecordParking(ParkingReading read) noexcept {
    return !read.missionActive && read.carAvailable && read.carStopped
        && read.matchingModel && read.sameRegisteredVehicle;
}
} // namespace livingworld
