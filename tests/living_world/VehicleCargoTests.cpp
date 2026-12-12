#include "VehicleCargo.h"
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    // Capacities per vehicle class.
    static_assert(CargoCapacity(VehicleClass::RoadCar, CargoCompartment::Boot) == 60);
    static_assert(CargoCapacity(VehicleClass::RoadCar, CargoCompartment::Glovebox) == 4);
    static_assert(CargoCapacity(VehicleClass::Motorbike, CargoCompartment::Boot) == 0);
    static_assert(CargoCapacity(VehicleClass::Motorbike, CargoCompartment::Saddlebags) == 8);
    static_assert(CargoCapacity(VehicleClass::Bicycle, CargoCompartment::Boot) == 0);
    static_assert(CargoCapacity(VehicleClass::Train, CargoCompartment::Boot) == 0);
    static_assert(CargoCapacity(VehicleClass::Trailer, CargoCompartment::Boot) == 200);

    // Weapons: valid ids only, ammo merges per weapon type, room per gun.
    static_assert(IsStorableWeapon(22) && IsStorableWeapon(31) && IsStorableWeapon(46));
    static_assert(!IsStorableWeapon(0) && !IsStorableWeapon(19) && !IsStorableWeapon(40) && !IsStorableWeapon(47));
    CargoHold boot{VehicleClass::RoadCar, CargoCompartment::Boot};
    CHECK(boot.Add(CargoKind::Weapon, 30, 120));
    CHECK(boot.Add(CargoKind::Weapon, 30, 60));
    CHECK(boot.Items().size() == 1 && boot.Items()[0].quantity == 180);
    CHECK(boot.Items()[0].label == "AK-47");
    CHECK(!boot.Add(CargoKind::Weapon, 19, 10));
    CHECK(!boot.Add(CargoKind::Weapon, 30, MaxAmmoPerStack));
    CHECK(boot.Used() == 4);

    // Cash: 1 unit per $50k, bounded stack.
    CHECK(boot.Add(CargoKind::Cash, 0, 120'000));
    CHECK(boot.Used() == 4 + 3);
    CHECK(!boot.Add(CargoKind::Cash, 7, 10)); // detail must be 0

    // Body: 40 units, never merges, only one fits with other cargo in a car boot.
    CHECK(boot.Add(CargoKind::Body, 7, 1));
    CHECK(boot.Used() == 47);
    CHECK(!boot.Add(CargoKind::Body, 7, 1));
    CHECK(!boot.Add(CargoKind::Body, 0, 1));
    CHECK(boot.Count(CargoKind::Body) == 1);

    // Sports gear (basketballs) fill the rest: 13 free units -> 4 balls.
    CHECK(boot.Add(CargoKind::SportsGear, 0, 4, "Basketball"));
    CHECK(!boot.Add(CargoKind::SportsGear, 0, 1));
    CHECK(boot.Free() == 1);

    // Take: partial and whole stacks.
    const auto ammo = boot.Take(0, 50);
    CHECK(ammo && ammo->kind == CargoKind::Weapon && ammo->quantity == 50);
    CHECK(boot.Items()[0].quantity == 130);
    const auto body = boot.Take(*boot.FindKind(CargoKind::Body), 1);
    CHECK(body && body->detail == 7 && !boot.Has(CargoKind::Body));
    CHECK(!boot.Take(99, 1));

    // Compartment rules.
    CargoHold glove{VehicleClass::RoadCar, CargoCompartment::Glovebox};
    CHECK(glove.Add(CargoKind::Weapon, 22, 34));         // a pistol fits
    CHECK(!glove.Add(CargoKind::Weapon, 24, 7));         // no room for a second gun
    CHECK(!glove.Add(CargoKind::Body, 7, 1));
    CargoHold roof{VehicleClass::RoadCar, CargoCompartment::RoofRack};
    CHECK(roof.Add(CargoKind::SpareWheel, 0, 1));
    CHECK(!roof.Add(CargoKind::Weapon, 22, 1));
    CargoHold bags{VehicleClass::Motorbike, CargoCompartment::Saddlebags};
    CHECK(!bags.Add(CargoKind::Body, 7, 1));
    CHECK(bags.Add(CargoKind::Drugs, 0, 8));
    CHECK(!bags.Add(CargoKind::Drugs, 0, 1));
    CargoHold none{VehicleClass::Bicycle, CargoCompartment::Boot};
    CHECK(!none.Add(CargoKind::Misc, 0, 1));
    CargoHold trailer{VehicleClass::Trailer, CargoCompartment::Boot};
    for (int i = 0; i < 5; ++i) CHECK(trailer.Add(CargoKind::Body, 100u + i, 1));
    CHECK(!trailer.Add(CargoKind::Body, 200, 1));
    return 0;
}
