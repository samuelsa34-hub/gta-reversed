#include "EstateStaffPolicy.h"
#include <iostream>
#include <limits>
#include <type_traits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)
struct Actor { int refs{}; };
int main() {
    using namespace livingworld;
    using R = EstateStaffRoster<Actor, 2>;
    using S = StaffStatus;
    static_assert(!std::is_move_constructible_v<R> && !std::is_copy_constructible_v<R>);
    static_assert(StaffOnDuty(8,8,16) && !StaffOnDuty(16,8,16));
    static_assert(StaffOnDuty(23,22,6) && StaffOnDuty(0,22,6) && !StaffOnDuty(6,22,6));
    static_assert(!StaffOnDuty(0,0,0) && !StaffOnDuty(24,22,6));
    constexpr StaffPoint center{0,0,0,0}, post{10,0,0,0};
    R r;
    Actor a{}, b{};
    auto reg = [](Actor*& p) { ++p->refs; };
    auto rel = [](Actor*& p) { --p->refs; p = nullptr; };
    CHECK(!r.Assign(0,StaffRole::Cook,8,16,post,center));
    CHECK(!r.Assign(1,StaffRole::Cook,8,8,post,center));
    CHECK(!r.Assign(1,StaffRole::Cook,8,24,post,center));
    CHECK(!r.Assign(1,static_cast<StaffRole>(99),8,16,post,center));
    CHECK(!r.Assign(1,StaffRole::Cook,8,16,{121,0,0,0},center));
    CHECK(!r.Assign(1,StaffRole::Cook,8,16,{10,0,26,0},center));
    CHECK(!r.Assign(1,StaffRole::Cook,8,16,{10,0,0,1},center));
    CHECK(!r.Assign(1,StaffRole::Cook,8,16,{std::numeric_limits<float>::quiet_NaN(),0,0,0},center));
    CHECK(r.Assign(1,StaffRole::Cook,8,16,post,center));
    CHECK(R::Status(*r.Find(1),7,false,post) == S::OffDuty);
    CHECK(R::Status(*r.Find(1),8,true,post) == S::Unlinked);
    CHECK(!r.Bind(1,&a,[](Actor*& p){p=nullptr;}));
    CHECK(!r.HasActor(&a));
    CHECK(r.Bind(1,&a,reg));
    const auto* stable = r.Find(1);
    CHECK(r.Assign(2,StaffRole::Bodyguard,22,6,center,center));
    CHECK(!r.SetPatrol(1,{20,0,0,0},center));
    CHECK(!r.SetPatrol(2,{5,0,0,0},center));
    CHECK(!r.SetPatrol(2,{16,0,0,0},center));
    CHECK(!r.SetPatrol(2,{10,0,2,0},center));
    CHECK(!r.SetPatrol(2,{10,0,0,1},center));
    CHECK(r.SetPatrol(2,{10,0,0,0},center));
    CHECK(r.Find(2)->patrol.x == 10);
    CHECK(!r.SetPatrol(2,{20,0,0,0},center) && r.Find(2)->patrol.x == 10);
    CHECK(!r.Assign(3,StaffRole::Assistant,8,16,post,center));
    CHECK(!r.Bind(2,&a,reg) && r.Bind(2,&b,reg));
    CHECK(R::Status(*stable,8,false,post) == S::Unavailable);
    CHECK(R::Status(*stable,8,true,{10,0,0,1}) == S::AwayFromPost);
    CHECK(R::Status(*stable,8,true,{10,0,2,0}) == S::AwayFromPost);
    CHECK(R::Status(*stable,8,true,post) == S::AtPost);
    CHECK(r.Assign(1,StaffRole::Maintenance,9,17,center,center));
    CHECK(r.Find(1) == stable && stable->actor == &a && a.refs == 1);
    CHECK(!r.Assign(1,StaffRole::Cook,9,9,post,center) && stable->role == StaffRole::Maintenance);
    CHECK(r.Unbind(1,rel) && a.refs == 0 && r.Find(1));
    CHECK(r.Remove(1,rel) && r.Assign(3,StaffRole::Assistant,8,16,post,center));
    CHECK(r.Assign(2,StaffRole::SecurityChief,22,6,center,center));
    CHECK(r.Find(2)->patrol.area == -1 && r.Find(2)->actor == &b);
    r.Clear(rel);
    CHECK(!r.Find(2) && !r.Find(3) && b.refs == 0);
    return 0;
}
