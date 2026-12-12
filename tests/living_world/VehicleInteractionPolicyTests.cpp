#include "VehicleInteractionPolicy.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    const VehicleBounds car{-1.f, 1.f, -2.5f, 2.5f, -0.5f, 1.0f};
    CHECK(ClassifyVehicleZone(0.f, 0.f, 0.f, car, true) == VehicleZone::Inside);
    CHECK(ClassifyVehicleZone(0.f, 3.2f, 0.f, car, false) == VehicleZone::Front);
    CHECK(ClassifyVehicleZone(0.f, -3.2f, 0.f, car, false) == VehicleZone::Rear);
    CHECK(ClassifyVehicleZone(-1.8f, 0.5f, 0.f, car, false) == VehicleZone::Left);
    CHECK(ClassifyVehicleZone(1.8f, -0.5f, 0.f, car, false) == VehicleZone::Right);
    CHECK(ClassifyVehicleZone(0.f, 0.f, 1.4f, car, false) == VehicleZone::Roof);
    CHECK(ClassifyVehicleZone(5.f, 0.f, 0.f, car, false) == VehicleZone::None);
    CHECK(ClassifyVehicleZone(0.f, 0.f, 9.f, car, false) == VehicleZone::None);
    CHECK(ClassifyVehicleZone(std::numeric_limits<float>::quiet_NaN(), 0.f, 0.f, car, false) == VehicleZone::None);
    CHECK(ClassifyVehicleZone(0.f, 3.f, 0.f, VehicleBounds{}, false) == VehicleZone::None);

    static_assert(NearestWheel(-1.f, 1.f) == WheelIndex::FrontLeft);
    static_assert(NearestWheel(-1.f, -1.f) == WheelIndex::RearLeft);
    static_assert(NearestWheel(1.f, 1.f) == WheelIndex::FrontRight);
    static_assert(NearestWheel(1.f, -1.f) == WheelIndex::RearRight);
    static_assert(NearestSideDoor(-1.f, -1.f, true) == DoorIndex::LeftRear);
    static_assert(NearestSideDoor(-1.f, -1.f, false) == DoorIndex::LeftFront);
    static_assert(NearestSideDoor(1.f, 1.f, true) == DoorIndex::RightFront);

    // Timed actions: complete after the duration, cancel if CJ walks away.
    WorkshopProgress p{WorkshopAction::ChangeWheel, 1000, 10.f, 10.f, 0.f};
    CHECK(TickWorkshop(p, 1000 + 7999, true, 10.f, 10.f, 0.f) == WorkshopTick::Running);
    CHECK(TickWorkshop(p, 1000 + 8000, true, 10.5f, 10.f, 0.f) == WorkshopTick::Completed);
    CHECK(TickWorkshop(p, 2000, true, 14.f, 10.f, 0.f) == WorkshopTick::Cancelled);
    CHECK(TickWorkshop(p, 2000, false, 10.f, 10.f, 0.f) == WorkshopTick::Cancelled);
    CHECK(TickWorkshop(WorkshopProgress{}, 2000, true, 0.f, 0.f, 0.f) == WorkshopTick::Idle);
    CHECK(WorkshopFraction(p, 5000) == 0.5f);
    // Timer wrap-around is handled by unsigned arithmetic.
    WorkshopProgress wrap{WorkshopAction::Wash, 0xFFFFFF00u, 0.f, 0.f, 0.f};
    CHECK(TickWorkshop(wrap, 0x00000F00u, true, 0.f, 0.f, 0.f) == WorkshopTick::Completed);

    static_assert(ValidCarColour(0) && ValidCarColour(126) && !ValidCarColour(127) && !ValidCarColour(-1));
    for (int a = 1; a <= 11; ++a) CHECK(WorkshopDurationMs(static_cast<WorkshopAction>(a)) > 0);
    return 0;
}
