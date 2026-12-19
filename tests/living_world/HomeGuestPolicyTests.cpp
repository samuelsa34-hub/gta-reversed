#include "HomeGuestPolicy.h"
#include <iostream>
#include <limits>
#include <cstdint>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while(false)

int main() {
    using namespace livingworld;
    constexpr GuestEligibility valid{true,true,true,true,true,false,400.f};
    static_assert(CanHostGuest(valid));
    static_assert(CanHostGuest({true,true,true,true,true,false,12100.f}));
    static_assert(!CanHostGuest({true,true,true,true,true,false,12100.1f}));
    static_assert(!CanHostGuest({true,true,true,false,true,false,0.f}));
    static_assert(!CanHostGuest({true,true,true,true,true,true,0.f}));
    static_assert(!CanHostGuest({false,true,true,true,true,false,0.f}));
    static_assert(!GuestSessionExpired(1'799'999u, 0u));
    static_assert(GuestSessionExpired(1'800'000u, 0u));
    static_assert(!GuestSessionExpired(0u, UINT32_MAX-10u));
    static_assert(GuestSessionExpired(1'800'010u, UINT32_MAX-10u));
    static_assert(MaxEstateGuests == 24);
    static_assert(EstateGuestTarget == 12);
    static_assert(GuestCapacityForStations(0) == 0);
    static_assert(GuestCapacityForStations(3) == 9);
    static_assert(GuestCapacityForStations(4) == 12);
    static_assert(GuestCapacityForStations(8) == 24);
    static_assert(GuestCapacityForStations(48) == 24);
    static_assert(GuestsNeeded(0,12,4,50) == 12);
    static_assert(GuestsNeeded(5,12,4,50) == 7);
    static_assert(GuestsNeeded(0,24,4,50) == 12);
    static_assert(GuestsNeeded(0,24,8,20) == 4);
    static_assert(GuestsNeeded(0,24,8,16) == 0);
    static_assert(GuestsNeeded(24,24,8,100) == 0);
    constexpr PhysicalObjectInteraction usable{true,false,true,true,true,4.f,4.f,1.f};
    static_assert(CanUsePhysicalHouseObject(usable));
    static_assert(CanUsePhysicalHouseObject({true,false,true,true,true,9.f,9.f,2.f}));
    static_assert(!CanUsePhysicalHouseObject({true,false,true,true,true,9.01f,9.f,0.f}));
    static_assert(!CanUsePhysicalHouseObject({true,false,true,true,false,1.f,1.f,0.f}));
    static_assert(!CanUsePhysicalHouseObject({true,true,true,true,true,1.f,1.f,0.f}));
    CHECK(!CanHostGuest({true,true,true,true,true,false,std::numeric_limits<float>::quiet_NaN()}));
    CHECK(!CanUsePhysicalHouseObject({true,false,true,true,true,
        std::numeric_limits<float>::infinity(),1.f,0.f}));
    return 0;
}
