#include "HeadquartersMeetingPolicy.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    using S = HqMeetingState;
    HqMeetingSession m;
    CHECK(!m.Start({1}, 0));
    CHECK(!m.Start({1,0,1}, 0));
    CHECK(m.Start({1,0,2}, 100));
    CHECK(m.Count() == 2 && m.Active());
    CHECK(!m.Start({3,4}, 100));
    CHECK(!m.BeginBriefing(100));
    m.Observe(101, true, true, true, {true,true,false});
    CHECK(m.Present() == 1 && !m.Ready());
    m.Observe(102, true, true, false, {true,false,true});
    CHECK(m.Present() == 2 && !m.Ready());
    m.Observe(103, true, true, true, {true,false,true});
    CHECK(m.Ready() && m.BeginBriefing(103));
    CHECK(!m.Finish(10'102));
    m.Observe(10'103, true, true, true, {true,false,true});
    CHECK(m.Finish(10'103) && m.State() == S::Completed);
    CHECK(!m.Finish(10'104) && !m.Cancel());
    CHECK(m.Start({1,2}, 0));
    m.Observe(1, true, true, true, {true,true});
    CHECK(m.BeginBriefing(1));
    m.Observe(2, true, true, true, {true,false});
    CHECK(m.State() == S::Cancelled);
    CHECK(m.Start({1,2}, 0));
    m.Observe(1, true, false, true, {true,true});
    CHECK(m.State() == S::Cancelled);
    CHECK(m.Start({1,2}, 0));
    m.Observe(1, false, true, true, {true,true});
    CHECK(m.State() == S::Cancelled);
    constexpr auto max = std::numeric_limits<std::uint32_t>::max();
    CHECK(m.Start({1,2,3,4,5,6,7}, max - 99));
    m.Observe(119'899, true, true, true, {true,true,true,true,true,true,true});
    CHECK(m.Active() && m.Present() == 7);
    m.Observe(119'900, true, true, true, {true,true,true,true,true,true,true});
    CHECK(m.State() == S::TimedOut && !m.BeginBriefing(119'900));
    return 0;
}
