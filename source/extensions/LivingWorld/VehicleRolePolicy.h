#pragma once
#include <cmath>
#include <cstdint>

namespace livingworld {

// In GTA SA, helicopters, planes, quads, monster trucks and trailers all derive
// from CAutomobile, so CVehicle::IsAutomobile() is true for every one of them;
// only the sub-type tells them apart. Living World must therefore classify on
// (type, sub-type) before sending road-driving orders to a vehicle.
//
// The integer values mirror eVehicleType (game_sa/Enums/eVehicleType.h).
namespace vehicletype {
inline constexpr int Automobile = 0, MonsterTruck = 1, Quad = 2, Heli = 3, Plane = 4,
                     Boat = 5, Train = 6, FakeHeli = 7, FakePlane = 8, Bike = 9,
                     Bmx = 10, Trailer = 11;
}

enum class VehicleClass : std::uint8_t {
    RoadCar,     // cars, vans, trucks, buses, quads, monster trucks
    Motorbike,
    Bicycle,
    Boat,
    Helicopter,
    Plane,
    Train,
    Trailer,
    Unknown
};

constexpr VehicleClass ClassifyVehicleType(int type, int subType) noexcept {
    using namespace vehicletype;
    switch (type) {
    case Automobile:
    case MonsterTruck:
    case Quad:
        switch (subType) {
        case Automobile:
        case MonsterTruck:
        case Quad: return VehicleClass::RoadCar;
        case Heli:
        case FakeHeli: return VehicleClass::Helicopter;
        case Plane:
        case FakePlane: return VehicleClass::Plane;
        case Boat: return VehicleClass::Boat; // amphibious sub-types: treat as boat
        case Trailer: return VehicleClass::Trailer;
        default: return VehicleClass::Unknown;
        }
    case Heli:
    case FakeHeli: return VehicleClass::Helicopter;
    case Plane:
    case FakePlane: return VehicleClass::Plane;
    case Boat: return VehicleClass::Boat;
    case Train: return VehicleClass::Train;
    case Bike: return VehicleClass::Motorbike;
    case Bmx: return VehicleClass::Bicycle;
    case Trailer: return VehicleClass::Trailer;
    default: return VehicleClass::Unknown;
    }
}

constexpr const char* VehicleClassName(VehicleClass c) noexcept {
    switch (c) {
    case VehicleClass::RoadCar: return "Car";
    case VehicleClass::Motorbike: return "Motorbike";
    case VehicleClass::Bicycle: return "Bicycle";
    case VehicleClass::Boat: return "Boat";
    case VehicleClass::Helicopter: return "Helicopter";
    case VehicleClass::Plane: return "Plane";
    case VehicleClass::Train: return "Train";
    case VehicleClass::Trailer: return "Trailer";
    case VehicleClass::Unknown: return "Unknown";
    }
    return "Unknown";
}

// The convoy, escorts and chauffeur use the road-traffic AI (GetCarToGoToCoors,
// TellCarToFollowOtherCar). Aircraft, boats and trains use other AI in GTA, so
// road orders would make them crash, beach or derail.
constexpr bool CanLeadConvoy(VehicleClass c) noexcept {
    return c == VehicleClass::RoadCar || c == VehicleClass::Motorbike;
}
constexpr bool CanEscort(VehicleClass c) noexcept {
    return c == VehicleClass::RoadCar || c == VehicleClass::Motorbike;
}
// Chauffeur, CJ boarding as passenger, pickup service and fleet: a car with
// passenger seats driven by a recruited follower.
constexpr bool CanBeChauffeured(VehicleClass c) noexcept {
    return c == VehicleClass::RoadCar;
}

// Escort search is done around CJ on the ground: reject anything flying above
// (a police helicopter 200m overhead is 0m away in 2D).
inline constexpr float EscortMaxHeightDifference = 6.0f;
inline bool EscortHeightAcceptable(float vehicleZ, float playerZ) noexcept {
    return std::isfinite(vehicleZ) && std::isfinite(playerZ) &&
        std::fabs(vehicleZ - playerZ) <= EscortMaxHeightDifference;
}

constexpr const char* VehicleRoleRefusal(VehicleClass c) noexcept {
    switch (c) {
    case VehicleClass::Helicopter:
    case VehicleClass::Plane: return "Aircraft use flight AI: not supported by road convoys or chauffeurs.";
    case VehicleClass::Boat: return "Boats need water routes: not supported by road convoys or chauffeurs.";
    case VehicleClass::Train: return "Trains run on rails: not supported.";
    case VehicleClass::Trailer: return "Trailers cannot be driven.";
    case VehicleClass::Bicycle: return "Bicycles are not supported by the traffic AI.";
    default: return "This vehicle type is not supported here.";
    }
}

} // namespace livingworld
