#include "LieutenantRoster.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <type_traits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    using Roster = LieutenantRoster<int, 2>;
    static_assert(!std::is_move_constructible_v<Roster>);
    static_assert(!std::is_copy_constructible_v<Roster>);
    Roster roster;
    int a{}, b{}, c{};
    int** refA{};
    int** refB{};
    unsigned released{};
    auto reg = [&](int*& actor) { if (actor == &a) refA = &actor; else refB = &actor; };
    auto release = [&](int*& actor) { ++released; actor = nullptr; };
    CHECK(!roster.Bind(0, &a, reg));
    CHECK(!roster.Bind(1, nullptr, reg));
    CHECK(roster.Bind(1, &a, reg));
    CHECK(!roster.Bind(2, &a, reg));
    CHECK(!roster.Bind(1, &b, reg));
    CHECK(roster.Bind(2, &b, reg));
    CHECK(!roster.Bind(3, &c, reg));
    CHECK(refA == &roster.Find(1)->actor && refB == &roster.Find(2)->actor);
    auto& m1 = roster.Find(1)->mission;
    auto& m2 = roster.Find(2)->mission;
    CHECK(m1.Configure(WorldMissionKind::GangMeeting, {"first"}, 100, 2500));
    CHECK(m2.Configure(WorldMissionKind::GangMeeting, {"second"}, 200, 2500));
    CHECK(m1.Start(0) && m2.Start(0));
    CHECK(m1.FinishCurrentObjective() && !m1.FinishCurrentObjective());
    CHECK(m1.RewardIfCompleted() == 2500 && m2.State() == WorldMissionState::Active);
    m2.Tick(200);
    CHECK(m2.State() == WorldMissionState::Failed);
    *refA = nullptr; // Simulates GTA invalidating its registered pointer.
    CHECK(roster.Clear(1, release) && released == 0);
    CHECK(roster.Find(2)->actor == &b && refB == &roster.Find(2)->actor);
    CHECK(roster.Bind(3, &c, reg));
    CHECK(roster.Find(3)->mission.State() == WorldMissionState::Unconfigured);
    roster.ClearAll(release);
    CHECK(released == 2 && !roster.Find(2) && !roster.Find(3));
    CHECK(LieutenantTargetsOverlap({0,0,0}, {24,0,9}));
    CHECK(!LieutenantTargetsOverlap({0,0,0}, {24.01f,0,0}));
    CHECK(LieutenantTargetsOverlap({0,0,0}, {std::numeric_limits<float>::quiet_NaN(),0,0}));
    return 0;
}
