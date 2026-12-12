#include "HeadquartersRoutinePolicy.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    using A = HqRoutineAction;
    constexpr HqRoutineReading ready{true,true,true,true,false,false};
    static_assert(DecideHqRoutine(ready) == A::WalkToOffice);
    static_assert(DecideHqRoutine({true,true,true,true,false,true}) == A::WorkAtOffice);
    static_assert(DecideHqRoutine({true,true,true,true,true,true}) == A::Break);
    static_assert(DecideHqRoutine({false,true,true,true,false,true}) == A::Suspended);
    static_assert(DecideHqRoutine({true,false,true,true,false,true}) == A::Suspended);
    static_assert(DecideHqRoutine({true,true,false,true,false,true}) == A::Suspended);
    static_assert(DecideHqRoutine({true,true,true,false,true,true}) == A::Suspended);
    static_assert(!HqOnBreak(89'999,0,4));
    static_assert(HqOnBreak(90'000,0,4));
    static_assert(!HqOnBreak(120'000,0,4));
    static_assert(HqOnBreak(30'000,0,2));
    static_assert(!HqOnBreak(30'000,0,1));
    HqRoutineClock clock;
    CHECK(!clock.Poll(30'000));
    clock.Enable(100);
    CHECK(clock.Enabled() && clock.Started() == 100);
    CHECK(!clock.Poll(30'099));
    CHECK(clock.Poll(30'100));
    CHECK(!clock.Poll(30'100));
    CHECK(clock.Poll(1'000'000));
    CHECK(!clock.Poll(1'000'001));
    clock.Disable();
    CHECK(!clock.Poll(2'000'000));
    constexpr auto max = std::numeric_limits<std::uint32_t>::max();
    clock.Enable(max - 99);
    CHECK(!clock.Poll(29'899));
    CHECK(clock.Poll(29'900));
    CHECK(HqOnBreak(89'900, max - 99, 4));
    return 0;
}
