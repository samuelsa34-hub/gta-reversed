#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace livingworld {

// Where CJ stands relative to a vehicle, in the vehicle's own frame:
// x = right, y = forward, z = up, using the model bounding box.
enum class VehicleZone : std::uint8_t { None, Inside, Front, Rear, Left, Right, Roof };

constexpr const char* VehicleZoneName(VehicleZone zone) noexcept {
    switch (zone) {
    case VehicleZone::None: return "Too far";
    case VehicleZone::Inside: return "Inside";
    case VehicleZone::Front: return "Front (bonnet)";
    case VehicleZone::Rear: return "Rear (boot)";
    case VehicleZone::Left: return "Left side";
    case VehicleZone::Right: return "Right side";
    case VehicleZone::Roof: return "On the roof";
    }
    return "Unknown";
}

struct VehicleBounds {
    float minX{}, maxX{}, minY{}, maxY{}, minZ{}, maxZ{};
};

inline constexpr float InteractionReach = 1.6f; // metres beyond the body

inline bool ValidBounds(const VehicleBounds& b) noexcept {
    return std::isfinite(b.minX) && std::isfinite(b.maxX) && std::isfinite(b.minY) &&
           std::isfinite(b.maxY) && std::isfinite(b.minZ) && std::isfinite(b.maxZ) &&
           b.minX < b.maxX && b.minY < b.maxY && b.minZ < b.maxZ;
}

inline VehicleZone ClassifyVehicleZone(float x, float y, float z, const VehicleBounds& b,
                                       bool insideVehicle) noexcept {
    if (insideVehicle) return VehicleZone::Inside;
    if (!ValidBounds(b) || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        return VehicleZone::None;
    const float r = InteractionReach;
    if (x < b.minX - r || x > b.maxX + r || y < b.minY - r || y > b.maxY + r ||
        z < b.minZ - 1.5f || z > b.maxZ + 2.0f) return VehicleZone::None;
    const bool overBody = x >= b.minX && x <= b.maxX && y >= b.minY && y <= b.maxY;
    if (overBody && z >= b.maxZ - 0.3f) return VehicleZone::Roof;
    const float frontEdge = b.maxY - 0.35f * (b.maxY - b.minY) * 0.5f;
    const float rearEdge = b.minY + 0.35f * (b.maxY - b.minY) * 0.5f;
    if (y >= frontEdge && std::fabs(x) <= std::max(std::fabs(b.minX), std::fabs(b.maxX)) + 0.3f)
        return VehicleZone::Front;
    if (y <= rearEdge && std::fabs(x) <= std::max(std::fabs(b.minX), std::fabs(b.maxX)) + 0.3f)
        return VehicleZone::Rear;
    return x < 0.f ? VehicleZone::Left : VehicleZone::Right;
}

// Wheel and door indices mirror eCarWheel and eDoors.
enum class WheelIndex : std::uint8_t { FrontLeft = 0, RearLeft = 1, FrontRight = 2, RearRight = 3 };
enum class DoorIndex : std::uint8_t { Bonnet = 0, Boot = 1, LeftFront = 2, RightFront = 3, LeftRear = 4, RightRear = 5 };

constexpr WheelIndex NearestWheel(float x, float y) noexcept {
    const bool front = y >= 0.f;
    if (x < 0.f) return front ? WheelIndex::FrontLeft : WheelIndex::RearLeft;
    return front ? WheelIndex::FrontRight : WheelIndex::RearRight;
}

constexpr const char* WheelName(WheelIndex w) noexcept {
    switch (w) {
    case WheelIndex::FrontLeft: return "front left";
    case WheelIndex::RearLeft: return "rear left";
    case WheelIndex::FrontRight: return "front right";
    case WheelIndex::RearRight: return "rear right";
    }
    return "?";
}

// Two-door cars only have front doors; standing behind the B-pillar still
// targets the front door then.
constexpr DoorIndex NearestSideDoor(float x, float y, bool hasRearDoors) noexcept {
    const bool rear = hasRearDoors && y < 0.f;
    if (x < 0.f) return rear ? DoorIndex::LeftRear : DoorIndex::LeftFront;
    return rear ? DoorIndex::RightRear : DoorIndex::RightFront;
}

constexpr const char* DoorName(DoorIndex d) noexcept {
    switch (d) {
    case DoorIndex::Bonnet: return "bonnet";
    case DoorIndex::Boot: return "boot";
    case DoorIndex::LeftFront: return "front left door";
    case DoorIndex::RightFront: return "front right door";
    case DoorIndex::LeftRear: return "rear left door";
    case DoorIndex::RightRear: return "rear right door";
    }
    return "?";
}

// Every action that changes the world is timed: CJ crouches or works for a
// few seconds and the action only applies if he stays next to the car.
enum class WorkshopAction : std::uint8_t {
    None, Wash, Repaint, FullRepair, RepairEngine, ReattachDoor, RepairWindscreen,
    ChangeWheel, LoadBody, UnloadBody, BuryBody, ExhumeBody
};

constexpr std::uint32_t WorkshopDurationMs(WorkshopAction a) noexcept {
    switch (a) {
    case WorkshopAction::Wash: return 4'000;
    case WorkshopAction::Repaint: return 6'000;
    case WorkshopAction::FullRepair: return 12'000;
    case WorkshopAction::RepairEngine: return 8'000;
    case WorkshopAction::ReattachDoor: return 6'000;
    case WorkshopAction::RepairWindscreen: return 8'000;
    case WorkshopAction::ChangeWheel: return 8'000;
    case WorkshopAction::LoadBody: return 5'000;
    case WorkshopAction::UnloadBody: return 4'000;
    case WorkshopAction::BuryBody: return 12'000;
    case WorkshopAction::ExhumeBody: return 10'000;
    case WorkshopAction::None: return 0;
    }
    return 0;
}

constexpr const char* WorkshopActionName(WorkshopAction a) noexcept {
    switch (a) {
    case WorkshopAction::None: return "None";
    case WorkshopAction::Wash: return "Washing the car";
    case WorkshopAction::Repaint: return "Repainting";
    case WorkshopAction::FullRepair: return "Full repair";
    case WorkshopAction::RepairEngine: return "Repairing the engine";
    case WorkshopAction::ReattachDoor: return "Refitting the door";
    case WorkshopAction::RepairWindscreen: return "Replacing the windscreen";
    case WorkshopAction::ChangeWheel: return "Changing the wheel";
    case WorkshopAction::LoadBody: return "Loading the body";
    case WorkshopAction::UnloadBody: return "Unloading the body";
    case WorkshopAction::BuryBody: return "Digging and burying";
    case WorkshopAction::ExhumeBody: return "Digging up";
    }
    return "?";
}

// A timed action keeps running only while CJ stays within 2.5m of where he
// started, is alive, on foot and not in a scripted mission.
struct WorkshopProgress {
    WorkshopAction action{WorkshopAction::None};
    std::uint32_t startMs{};
    float startX{}, startY{}, startZ{};
};

enum class WorkshopTick : std::uint8_t { Idle, Running, Completed, Cancelled };

inline WorkshopTick TickWorkshop(const WorkshopProgress& p, std::uint32_t nowMs, bool playerOk,
                                 float x, float y, float z) noexcept {
    if (p.action == WorkshopAction::None) return WorkshopTick::Idle;
    if (!playerOk || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        return WorkshopTick::Cancelled;
    const float dx = x - p.startX, dy = y - p.startY, dz = z - p.startZ;
    if (dx * dx + dy * dy > 2.5f * 2.5f || std::fabs(dz) > 1.5f) return WorkshopTick::Cancelled;
    return nowMs - p.startMs >= WorkshopDurationMs(p.action) ? WorkshopTick::Completed
                                                              : WorkshopTick::Running;
}

inline float WorkshopFraction(const WorkshopProgress& p, std::uint32_t nowMs) noexcept {
    const auto total = WorkshopDurationMs(p.action);
    if (!total) return 0.f;
    const float f = static_cast<float>(nowMs - p.startMs) / static_cast<float>(total);
    return f < 0.f ? 0.f : f > 1.f ? 1.f : f;
}

// GTA SA has 127 car colours (carcols.dat indices 0-126).
constexpr bool ValidCarColour(int index) noexcept { return index >= 0 && index <= 126; }

} // namespace livingworld
