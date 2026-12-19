#include "EstateAssignmentPolicy.h"
#include <iostream>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    const std::vector<HouseSpot> zones{
        {1,HouseStation::Pool,{0,0,0}},
        {2,HouseStation::LieutenantOffice,{2,0,0}},
        {3,HouseStation::Cinema,{4,0,0}},
        {4,HouseStation::ExecutiveMeeting,{6,0,0}},
        {5,HouseStation::Barbecue,{8,0,0}}
    };
    CHECK(IsCommandRoom(HouseStation::LieutenantOffice));
    CHECK(IsCommandRoom(HouseStation::ExecutiveMeeting));
    CHECK(!IsCommandRoom(HouseStation::Pool));
    CHECK(ChooseEstateStationIndex(zones, true, 0) == 1);
    CHECK(ChooseEstateStationIndex(zones, true, 1) == 3);
    CHECK(ChooseEstateStationIndex(zones, true, 2) == 1);
    CHECK(ChooseEstateStationIndex(zones, false, 0) == 0);
    CHECK(ChooseEstateStationIndex(zones, false, 1) == 2);
    CHECK(ChooseEstateStationIndex(zones, false, 2) == 4);
    CHECK(ChooseEstateStationIndex(zones, false, 3) == 0);
    const std::vector<HouseSpot> officeOnly{{1,HouseStation::LieutenantOffice,{0,0,0}}};
    CHECK(ChooseEstateStationIndex(officeOnly, false, 0) == 0);
    const std::vector<HouseSpot> empty{};
    CHECK(ChooseEstateStationIndex(empty, false, 4) == 0);
}
