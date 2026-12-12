#include "DriverAssignmentPolicy.h"

#include <iostream>
#include <limits>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while(false)

int main() {
    using namespace livingworld;
    constexpr DriverAssignmentEligibility eligible{true, true, true, true, true, true, true, false, 100.f, 100.f};
    static_assert(CanRequestDriverAssignment(eligible));
    auto e = eligible;
    e.empty = false;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.recruitedFollower = false;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.followerAvailable = false;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.missionActive = true;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.playerOnFoot = false;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.stopped = false;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.carToPlayerDistSq = 625.f;
    CHECK(CanRequestDriverAssignment(e));
    e.carToPlayerDistSq = 625.1f;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.followerToCarDistSq = 900.f;
    CHECK(CanRequestDriverAssignment(e));
    e.followerToCarDistSq = 900.1f;
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.carToPlayerDistSq = std::numeric_limits<float>::quiet_NaN();
    CHECK(!CanRequestDriverAssignment(e));
    e = eligible; e.followerToCarDistSq = -1.f;
    CHECK(!CanRequestDriverAssignment(e));
}
