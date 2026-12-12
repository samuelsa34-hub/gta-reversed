#include "HouseActivityPolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while(false)

int main() {
    using namespace livingworld;
    static_assert(CanRequestHouseAction(false, true, true, 9.0f, 3.0f));
    static_assert(!CanRequestHouseAction(true, true, true, 0.0f, 3.0f));
    static_assert(!CanRequestHouseAction(false, false, true, 0.0f, 3.0f));
    static_assert(!CanRequestHouseAction(false, true, true, 9.01f, 3.0f));
    HouseActivityPolicy p;
    CHECK(!p.AddSpot(HouseStation::Music, {1, 0, 0}));
    CHECK(p.SetHome({100, 100, 10}));
    CHECK(!p.AddSpot(HouseStation::Music, {230, 100, 10}));
    CHECK(!p.AddSpot(HouseStation::Music, {100, 100, 40}));
    CHECK(p.AddSpot(HouseStation::Music, {101, 100, 10}) == 1);
    CHECK(!p.AddSpot(HouseStation::Lounge, {101, 100, 10}));
    CHECK(p.AddSpot(HouseStation::Television, {110, 110, 10}) == 2);
    CHECK(p.Find(1) && p.Find(1)->type == HouseStation::Music);
    const auto old = p.Spots();
    auto invalid = old;
    invalid[1].id = 1;
    CHECK(!p.Restore(true, {100,100,10}, invalid, 4));
    CHECK(p.Spots().size() == 2);
    CHECK(!p.Restore(true, {100,100,10}, old, 2));
    CHECK(p.Restore(true, {100,100,10}, old, 30));
    CHECK(p.NextId() == 30);
    CHECK(p.AddSpot(HouseStation::Computer, {115,115,10}) == 30);
    CHECK(p.AddSpot(HouseStation::Pool, {140,140,10}) == 31);
    CHECK(p.AddSpot(HouseStation::Barbecue, {142,140,10}) == 32);
    CHECK(p.AddSpot(HouseStation::LieutenantOffice, {146,140,10}) == 33);
    CHECK(p.AddSpot(HouseStation::Cinema, {148,140,10}) == 34);
    CHECK(p.AddSpot(HouseStation::PetPlay, {150,140,10}) == 35);
    CHECK(p.AddSpot(HouseStation::PrivateSuite, {152,140,10}) == 36);
    CHECK(p.Spots().size() == 9);
    static_assert(!IsValidHouseStationValue(-1));
    static_assert(!IsValidHouseStationValue(256));
    static_assert(!IsValidHouseStationValue(24));
    HouseActivityPolicy all;
    CHECK(all.SetHome({0,0,0}));
    for (std::int64_t i = 0; i <= static_cast<std::int64_t>(HouseStation::PrivateSuite); ++i) {
        CHECK(IsValidHouseStationValue(i));
        CHECK(all.AddSpot(static_cast<HouseStation>(i), {static_cast<float>(i * 2), 0.f, 0.f}));
    }
    HouseActivityPolicy loaded;
    CHECK(loaded.Restore(true, all.Home(), all.Spots(), all.NextId()));
    CHECK(loaded.Spots().size() == 24);
    for (std::size_t i = 0; i < loaded.Spots().size(); ++i) {
        CHECK(loaded.Spots()[i].type == all.Spots()[i].type);
    }
    CHECK(p.SetHome({0,0,0}));
    CHECK(p.Spots().empty());
    CHECK(!p.SetHome({std::numeric_limits<float>::quiet_NaN(),0,0}));
    CHECK(p.HasHome());
}
