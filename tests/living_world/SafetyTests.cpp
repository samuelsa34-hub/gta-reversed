#include "../../source/extensions/LivingWorld/RouteSafety.h"
#include "../../source/extensions/LivingWorld/FollowSafety.h"
#include <iostream>
#include <cstdint>
#include <limits>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while(false)

int main() {
    using namespace livingworld;
    static_assert(!HasRoutePoint(0, 0));
    static_assert(HasRoutePoint(0, 1));
    static_assert(!HasRoutePoint(1, 1));

    std::uint32_t index = 0;
    CHECK(!AdvanceRoutePoint(index, 0) && index == 0);
    CHECK(!AdvanceRoutePoint(index, 1) && index == 1);
    index = 0;
    CHECK(AdvanceRoutePoint(index, 3) && index == 1);
    CHECK(AdvanceRoutePoint(index, 3) && index == 2);
    CHECK(!AdvanceRoutePoint(index, 3) && index == 3);
    CHECK(!AdvanceRoutePoint(index, 3) && index == 3);
    index = UINT32_MAX;
    CHECK(!AdvanceRoutePoint(index, 3) && index == 3);

    CHECK(ClampFollowDistance(-50.0f) == 0);
    CHECK(ClampFollowDistance(0.0f) == 0);
    CHECK(ClampFollowDistance(15.7f) == 15);
    CHECK(ClampFollowDistance(255.0f) == 255);
    CHECK(ClampFollowDistance(1000.0f) == 255);
    CHECK(ClampFollowDistance(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(ClampFollowDistance(std::numeric_limits<float>::infinity()) == 0);
}
