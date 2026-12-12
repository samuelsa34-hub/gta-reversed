#include "stubs/StdInc.h"
#include "stubs/CarAI.h"
#include "../../source/extensions/LivingWorld/ConvoyRuntime.h"
#include <limits>
#include <iostream>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while(false)

int main() {
    using livingworld::ConvoyRuntime;
    CVehicle leader{}, follower{};
    leader.m_pDriver = &leader;
    follower.m_pDriver = &follower;
    CHECK(!ConvoyRuntime::FollowVehicle(nullptr, &leader, 20.0f));
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, nullptr, 20.0f));
    CHECK(!ConvoyRuntime::FollowVehicle(&leader, &leader, 20.0f));
    follower.m_pDriver = nullptr;
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f));
    follower.m_pDriver = &follower;
    follower.vehicleFlags.bEngineBroken = true;
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f));
    follower.vehicleFlags.bEngineBroken = false;
    CHECK(ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f));
    CHECK(CCarAI::followCalls == 1 && CCarAI::lastFollower == &follower && CCarAI::lastLeader == &leader);
    CHECK(CCarAI::lastGap == 20.0f);

    const auto nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!ConvoyRuntime::DriveToWaypoint(nullptr, CVector{1.f,2.f,3.f}, 40));
    CHECK(!ConvoyRuntime::DriveToWaypoint(&follower, CVector{nan,2.f,3.f}, 40));
    CHECK(CCarAI::driveCalls == 0);
    CHECK(ConvoyRuntime::DriveToWaypoint(&follower, CVector{1.f,2.f,3.f}, 255));
    CHECK(follower.m_autoPilot.cruiseSpeed == 90);
    CHECK(CCarAI::lastDrivingStyle == DRIVING_STYLE_STOP_FOR_CARS);
    CHECK(CCarAI::lastDestination.y == 2.f && !CCarAI::lastSetCruise);
    CHECK(ConvoyRuntime::DriveToWaypoint(&follower, CVector{4.f,5.f,6.f}, 1));
    CHECK(follower.m_autoPilot.cruiseSpeed == 8);
    CHECK(CCarAI::driveCalls == 2);
    CHECK(ConvoyRuntime::HoldVehicle(&follower));
    CHECK(follower.m_autoPilot.mission == MISSION_NONE && follower.m_autoPilot.cruiseSpeed == 0);
    CHECK(!ConvoyRuntime::HoldVehicle(nullptr));
}
