#include "StaffRoutinePolicy.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    using A = StaffRoutineAction;
    CHECK(StaffShiftPhase(480, 8, 16, 4) == A::Stand);
    CHECK(StaffShiftPhase(659, 8, 16, 4) == A::Stand);
    CHECK(StaffShiftPhase(660, 8, 16, 4) == A::Break);
    CHECK(StaffShiftPhase(689, 8, 16, 4) == A::Break);
    CHECK(StaffShiftPhase(690, 8, 16, 4) == A::Stand);
    CHECK(StaffShiftPhase(660, 8, 16, 7) == A::Stand);
    CHECK(StaffShiftPhase(690, 8, 16, 7) == A::Break);
    CHECK(StaffShiftPhase(960, 8, 16, 4) == A::OffDuty);
    CHECK(StaffShiftPhase(60, 22, 6, 4) == A::Break);
    CHECK(StaffShiftPhase(90, 22, 6, 4) == A::Stand);
    CHECK(StaffShiftPhase(360, 22, 6, 4) == A::OffDuty);
    CHECK(StaffShiftPhase(660, 8, 12, 4) == A::Stand);
    CHECK(StaffShiftPhase(1440, 8, 16, 4) == A::OffDuty);
    CHECK(StaffShiftPhase(480, 8, 8, 4) == A::OffDuty);
    CHECK(!StaffPatrolSecond(0, 2) && StaffPatrolSecond(20, 2));
    CHECK(StaffPatrolSecond(0, 3) && !StaffPatrolSecond(20, 3));
    CHECK(DecideStaffRoutine({true,true,true,true,false,A::Stand}) == A::Walk);
    CHECK(DecideStaffRoutine({true,true,true,true,true,A::Stand}) == A::Stand);
    CHECK(DecideStaffRoutine({true,true,true,true,false,A::Break}) == A::Break);
    CHECK(DecideStaffRoutine({true,true,true,true,false,A::OffDuty}) == A::OffDuty);
    CHECK(DecideStaffRoutine({false,true,true,true,true,A::Stand}) == A::Suspended);
    CHECK(DecideStaffRoutine({true,false,true,true,true,A::Stand}) == A::Suspended);
    CHECK(DecideStaffRoutine({true,true,false,true,true,A::Stand}) == A::Suspended);
    CHECK(DecideStaffRoutine({true,true,true,false,true,A::Stand}) == A::Suspended);
    StaffRoutineClock clock;
    CHECK(!clock.Poll(100000));
    constexpr auto max = std::numeric_limits<std::uint32_t>::max();
    clock.Enable(max - 99);
    CHECK(!clock.Poll(14899));
    CHECK(clock.Poll(14900));
    CHECK(!clock.Poll(14900));
    CHECK(clock.Poll(99999));
    CHECK(!clock.Poll(99999));
    CHECK(clock.Next(3) == 0 && clock.Next(3) == 1 && clock.Next(3) == 2 && clock.Next(3) == 0);
    CHECK(clock.Next(0) == 0);
    clock.Disable();
    CHECK(!clock.Poll(200000));
    return 0;
}
