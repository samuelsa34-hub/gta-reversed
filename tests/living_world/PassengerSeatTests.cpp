#include "SeatSelection.h"

#include <array>
#include <iostream>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at line " << __LINE__ << "\n"; return 1; } } while(false)

int main() {
    using livingworld::ChoosePassengerSeat;
    static_assert(ChoosePassengerSeat(0, {false, false, false}) == -1);
    static_assert(ChoosePassengerSeat(1, {false, false, false}) == 0);
    static_assert(ChoosePassengerSeat(2, {false, false, false}) == 1);
    static_assert(ChoosePassengerSeat(3, {false, false, false}) == 1);
    CHECK(ChoosePassengerSeat(3, {false, true, false}) == 2);
    CHECK(ChoosePassengerSeat(3, {false, true, true}) == 0);
    CHECK(ChoosePassengerSeat(3, {true, true, true}) == -1);
    CHECK(ChoosePassengerSeat(2, {true, true, false}) == -1);
    CHECK(ChoosePassengerSeat(8, {true, true, true}) == -1);
    return 0;
}
