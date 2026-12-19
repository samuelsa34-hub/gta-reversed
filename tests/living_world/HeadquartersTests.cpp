#include "HeadquartersPolicy.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    constexpr auto duty = HeadquartersDuty::Planning;
    HeadquartersPolicy hq;
    const HeadquartersPosition origin{0,0,0,1};
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!hq.Assign(1, duty, origin));
    CHECK(!hq.SetCenter({nan,0,0,1}));
    CHECK(!hq.SetCenter({0,0,0,-1}));
    CHECK(hq.SetCenter(origin));
    CHECK(!hq.Assign(0, duty, origin));
    CHECK(!hq.Assign(1, static_cast<HeadquartersDuty>(99), origin));
    CHECK(!hq.Assign(1, duty, {121,0,0,1}));
    CHECK(!hq.Assign(1, duty, {0,0,26,1}));
    CHECK(!hq.Assign(1, duty, {0,0,0,2}));
    CHECK(hq.Assign(1, duty, origin));
    CHECK(!hq.SetCenter({30,0,0,1}));
    CHECK(!hq.Assign(2, duty, {6,0,0,1}));
    CHECK(hq.Assign(2, HeadquartersDuty::Security, {0,0,5,1}));
    CHECK(hq.CanBriefAtOffice(1, {3,0,1.5f,1}, origin, true));
    CHECK(!hq.CanBriefAtOffice(1, origin, origin, false));
    CHECK(!hq.CanBriefAtOffice(1, origin, {0,0,0,2}, true));
    CHECK(!hq.CanBriefAtOffice(1, origin, {0,0,5,1}, true));
    CHECK(!hq.AtOffice(1, {3.01f,0,0,1}));
    CHECK(!hq.AtOffice(1, {nan,0,0,1}));
    CHECK(!hq.AtOffice(0, origin));
    CHECK(!hq.Assign(1, duty, {0,0,5,1}));
    CHECK(hq.AtOffice(1, origin));
    CHECK(hq.Assign(1, HeadquartersDuty::Transport, {10,0,0,1}));
    CHECK(hq.Find(1)->duty == HeadquartersDuty::Transport);
    CHECK(!hq.AtOffice(1, origin));
    for (std::uint32_t i = 3; i <= 7; ++i) CHECK(hq.Assign(i, duty, {10.f * i,0,0,1}));
    CHECK(!hq.Assign(8, duty, {80,0,0,1}));
    CHECK(hq.Remove(3));
    CHECK(hq.Assign(8, duty, {80,0,0,1}));
    CHECK(hq.Assign(7, duty, {100,0,0,1}));
    CHECK(hq.Find(8) && hq.Find(7));
    CHECK(!hq.Remove(3));
    for (const auto id : {1u,2u,4u,5u,6u,7u,8u}) CHECK(hq.Remove(id));
    CHECK(hq.SetCenter({100,0,0,2}));
    CHECK(!hq.Find(1));
    return 0;
}
