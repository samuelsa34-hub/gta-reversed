#include "HqConvoyOrder.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    using S = HqConvoyOrderState;
    HqConvoyOrder order;
    constexpr HqConvoyDestination target{10, 20, 30};
    CHECK(!order.Prepare(0, target, 35, 0, true));
    CHECK(!order.Prepare(1, target, 35, 0, false));
    CHECK(!order.Prepare(1, target, 7, 0, true));
    CHECK(!order.Prepare(1, target, 91, 0, true));
    CHECK(!order.Prepare(1, {0, 0, std::numeric_limits<float>::infinity()}, 35, 0, true));
    CHECK(order.Prepare(1, target, 35, 100, true));
    CHECK(!order.Prepare(2, {5, 6, 7}, 20, 101, true));
    CHECK(order.Issuer() == 1 && order.Destination().x == 10 && order.Speed() == 35);
    CHECK(!order.CanDispatch(101, false));
    CHECK(!order.Finish(true));
    CHECK(order.CanDispatch(102, true));
    CHECK(order.MarkDispatched(102, true));
    CHECK(!order.MarkDispatched(103, true) && !order.Cancel());
    CHECK(!order.Prepare(2, target, 20, 104, true));
    order.Tick(1'000'000);
    CHECK(order.Dispatched());
    CHECK(order.Finish(true) && order.State() == S::Arrived);
    CHECK(!order.Finish(false));
    CHECK(order.Prepare(2, target, 8, 0, true));
    CHECK(order.Cancel() && order.State() == S::Cancelled);
    CHECK(!order.CanDispatch(1, true));
    CHECK(order.Prepare(3, target, 90, 0, true));
    CHECK(order.MarkDispatched(1, true));
    CHECK(order.Finish(false) && order.State() == S::Interrupted);
    constexpr auto max = std::numeric_limits<std::uint32_t>::max();
    CHECK(order.Prepare(4, target, 35, max - 99, true));
    CHECK(order.CanDispatch(299'899, true));
    CHECK(!order.CanDispatch(299'900, true) && order.State() == S::Expired);
    CHECK(!order.MarkDispatched(299'901, true));
    return 0;
}
