#pragma once
namespace livingworld {
struct ParkingReading {
    bool missionActive{};
    bool carAvailable{};
    bool carStopped{};
    bool matchingModel{};
    float distanceSquared{};
};
constexpr bool CanRecordParking(ParkingReading read) noexcept {
    return !read.missionActive && read.carAvailable && read.carStopped && read.matchingModel
        && read.distanceSquared >= 0.0f && read.distanceSquared <= 35.0f * 35.0f;
}
} // namespace livingworld
