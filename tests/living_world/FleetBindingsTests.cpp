#include "FleetBindings.h"
#include <iostream>
#include <limits>
#include <type_traits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

struct Car { int refs{}; float score{}; };
struct Driver { int refs{}; };
int main() {
    using Fleet = livingworld::FleetBindings<Car, Driver, 3>;
    static_assert(!std::is_copy_constructible_v<Fleet> && !std::is_move_constructible_v<Fleet>);
    Fleet f;
    Car a{0,100}, b{0,25}, c{0,25}, d{0,1};
    Driver x{}, y{}, z{}, w{};
    auto reg = [](auto*& p) { ++p->refs; };
    auto rel = [](auto*& p) { --p->refs; p = nullptr; };
    auto score = [](const auto& e) { return e.car->score; };
    CHECK(!f.Bind(0,&a,&x,reg,rel));
    CHECK(!f.Bind(1,nullptr,&x,reg,rel));
    CHECK(f.Bind(3,&a,&x,reg,rel));
    const auto* stable = f.Find(3);
    CHECK(!f.Bind(3,&b,&y,reg,rel));
    CHECK(!f.Bind(2,&a,&y,reg,rel));
    CHECK(!f.Bind(2,&b,&x,reg,rel));
    CHECK(f.Bind(2,&b,&y,reg,rel));
    CHECK(f.Bind(1,&c,&z,reg,rel));
    CHECK(!f.Bind(4,&d,&w,reg,rel));
    CHECK(f.Find(3) == stable && a.refs == 1 && x.refs == 1);
    CHECK(f.Choose(score,5)->id == 1);
    CHECK(!f.Choose(score,4));
    CHECK(!f.Choose(score,-1));
    c.score = std::numeric_limits<float>::quiet_NaN();
    CHECK(f.Choose(score,10)->id == 2);
    b.score = -1;
    CHECK(f.Choose(score,10)->id == 3);
    CHECK(f.Clear(2,rel) && b.refs == 0 && y.refs == 0);
    CHECK(f.Bind(4,&d,&w,reg,rel));
    CHECK(f.Choose(score,10)->id == 4);
    // Simulate native reference invalidation in a stable slot.
    const_cast<Fleet::Entry*>(f.Find(4))->car = nullptr;
    d.refs = 0;
    f.Prune(rel);
    CHECK(!f.Find(4) && w.refs == 0);
    f.ClearAll(rel);
    CHECK(a.refs == 0 && x.refs == 0 && c.refs == 0 && z.refs == 0);
    CHECK(!f.Choose(score,100));
    return 0;
}
