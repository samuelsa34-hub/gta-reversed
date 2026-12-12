#include "VehicleRolePolicy.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    namespace t = vehicletype;
    // CAutomobile family: the sub-type decides.
    static_assert(ClassifyVehicleType(t::Automobile, t::Automobile) == VehicleClass::RoadCar);
    static_assert(ClassifyVehicleType(t::Automobile, t::Quad) == VehicleClass::RoadCar);
    static_assert(ClassifyVehicleType(t::Automobile, t::MonsterTruck) == VehicleClass::RoadCar);
    static_assert(ClassifyVehicleType(t::Automobile, t::Heli) == VehicleClass::Helicopter);
    static_assert(ClassifyVehicleType(t::Automobile, t::Plane) == VehicleClass::Plane);
    static_assert(ClassifyVehicleType(t::Automobile, t::FakeHeli) == VehicleClass::Helicopter);
    static_assert(ClassifyVehicleType(t::Automobile, t::FakePlane) == VehicleClass::Plane);
    static_assert(ClassifyVehicleType(t::Automobile, t::Trailer) == VehicleClass::Trailer);
    // Other base types.
    static_assert(ClassifyVehicleType(t::Boat, t::Boat) == VehicleClass::Boat);
    static_assert(ClassifyVehicleType(t::Train, t::Train) == VehicleClass::Train);
    static_assert(ClassifyVehicleType(t::Bike, t::Bike) == VehicleClass::Motorbike);
    static_assert(ClassifyVehicleType(t::Bike, t::Bmx) == VehicleClass::Motorbike);
    static_assert(ClassifyVehicleType(t::Bmx, t::Bmx) == VehicleClass::Bicycle);
    static_assert(ClassifyVehicleType(-1, 0) == VehicleClass::Unknown);
    static_assert(ClassifyVehicleType(42, 0) == VehicleClass::Unknown);

    // Roles: only road vehicles get road AI orders.
    for (const auto c : {VehicleClass::Helicopter, VehicleClass::Plane, VehicleClass::Boat,
                         VehicleClass::Train, VehicleClass::Trailer, VehicleClass::Bicycle,
                         VehicleClass::Unknown}) {
        CHECK(!CanLeadConvoy(c) && !CanEscort(c) && !CanBeChauffeured(c));
        CHECK(VehicleRoleRefusal(c)[0] != '\0');
    }
    CHECK(CanLeadConvoy(VehicleClass::RoadCar) && CanEscort(VehicleClass::RoadCar) &&
          CanBeChauffeured(VehicleClass::RoadCar));
    CHECK(CanLeadConvoy(VehicleClass::Motorbike) && CanEscort(VehicleClass::Motorbike) &&
          !CanBeChauffeured(VehicleClass::Motorbike));

    // Escorts must be at street level, not flying overhead.
    CHECK(EscortHeightAcceptable(10.f, 12.f));
    CHECK(!EscortHeightAcceptable(210.f, 12.f));
    CHECK(!EscortHeightAcceptable(std::numeric_limits<float>::quiet_NaN(), 0.f));
    return 0;
}
