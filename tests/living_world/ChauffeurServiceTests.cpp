#include "ChauffeurService.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    using K = ServiceKind;
    using S = ServiceState;
    using A = ServiceAction;
    ChauffeurServiceBridge bridge{};
    CHECK(bridge.convoyActive && bridge.convoyRegistered); // conservative startup
    bridge.PublishConvoyState(false, false);
    CHECK(!bridge.convoyActive && !bridge.convoyRegistered);
    bridge.PublishConvoyState(true, false); // parked convoy: house tasks allowed
    CHECK(!bridge.convoyActive && bridge.convoyRegistered);
    bridge.PublishConvoyState(true, true);
    CHECK(bridge.convoyActive && bridge.convoyRegistered);
    bridge.PublishConvoyState(false, true); // transient inconsistent snapshot: fail closed
    CHECK(bridge.convoyActive && bridge.convoyRegistered);
    bridge.PublishConvoyState(true, false); // stopped, still reserved
    CHECK(!bridge.convoyActive && bridge.convoyRegistered);
    bridge.PublishConvoyState(false, false);
    CHECK(!bridge.convoyActive && !bridge.convoyRegistered);
    ChauffeurService s;
    constexpr ServicePoint target{0,0,0}, car{100,0,0};
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!s.Start(K::Pickup, target, car, target, 0, false));
    CHECK(!s.Start(K::Pickup, {nan,0,0}, car, target, 0, true));
    CHECK(!s.Start(K::Pickup, target, {301,0,0}, target, 0, true));
    CHECK(!s.Start(K::Pickup, target, car, {7,0,0}, 0, true));
    CHECK(!s.Start(K::GarageReturn, target, car, target, 0, true));
    CHECK(s.Start(K::Pickup, target, car, target, 100, true));
    CHECK(!s.Start(K::Pickup, car, car, car, 101, true));
    CHECK(s.Target().x == 0);
    CHECK(s.Observe(101, true, true, false, {0,0,3}, target) == A::None);
    CHECK(s.Observe(102, true, true, false, {6,0,0}, target) == A::Hold);
    CHECK(s.AcknowledgeHold(true) && s.State() == S::Stopping);
    CHECK(s.Observe(103, true, false, false, target, target) == A::None);
    CHECK(s.Observe(104, true, false, true, target, target) == A::ConfirmStopped);
    CHECK(s.AcknowledgeStopped(true) && s.State() == S::Ready && !s.Active());
    CHECK(!s.AcknowledgeStopped(true));
    CHECK(s.Start(K::Pickup, target, car, target, 0, true));
    CHECK(s.Observe(1, true, true, false, car, {7,0,0}) == A::Abort);
    CHECK(s.State() == S::Interrupted);
    CHECK(s.Start(K::GarageReturn, target, car, car, 0, true));
    CHECK(s.Observe(1, true, true, false, target, {900,0,0}) == A::Hold);
    CHECK(s.AcknowledgeHold(true));
    CHECK(s.Observe(2, true, false, true, {7,0,0}, car) == A::Abort);
    CHECK(s.Start(K::Pickup, target, car, target, 0, true));
    CHECK(s.Observe(1, false, true, false, car, target) == A::Abort);
    CHECK(s.Start(K::Pickup, target, car, target, 0, true));
    CHECK(s.Observe(1, true, false, false, car, target) == A::Abort);
    CHECK(s.Start(K::Pickup, target, car, target, 0, true));
    CHECK(s.Observe(1, true, true, false, target, target) == A::Hold);
    CHECK(!s.AcknowledgeHold(false) && s.State() == S::Interrupted);
    CHECK(s.Start(K::Pickup, target, car, target, 0, true));
    CHECK(s.Cancel() && !s.Cancel());
    constexpr auto max = std::numeric_limits<std::uint32_t>::max();
    CHECK(s.Start(K::Pickup, target, car, target, max - 99, true));
    CHECK(s.Observe(179'899, true, true, false, car, target) == A::None);
    CHECK(s.Observe(179'900, true, true, false, car, target) == A::Abort);
    CHECK(s.State() == S::TimedOut);
    return 0;
}
