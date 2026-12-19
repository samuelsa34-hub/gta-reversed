#include "stubs/StdInc.h"
#include "stubs/CarAI.h"
#include "stubs/CarCtrl.h"
#include "../../source/extensions/LivingWorld/ConvoyRuntime.h"
#include <limits>
#include <iostream>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while(false)

int main() {
    using livingworld::ConvoyRuntime;
    CPed npc{}, player{.isPlayer = true};
    CVehicle leader{}, follower{};
    leader.m_pDriver = &npc;
    follower.m_pDriver = &npc;


    // FollowVehicle
    CHECK(!ConvoyRuntime::FollowVehicle(nullptr, &leader, 20.0f, 40));
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, nullptr, 20.0f, 40));
    CHECK(!ConvoyRuntime::FollowVehicle(&leader, &leader, 20.0f, 40));
    follower.m_pDriver = nullptr;
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f, 40));
    follower.m_pDriver = &player; // CJ driving: never take control of the player's car.
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f, 40));
    follower.m_pDriver = &npc;
    follower.vehicleFlags.bEngineBroken = true;
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f, 40));
    follower.vehicleFlags.bEngineBroken = false;
    CHECK(CCarAI::followCalls == 0);

    follower.m_autoPilot.m_nCruiseSpeed = 12; // typical ambient speed
    CHECK(ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f, 40));
    CHECK(CCarAI::followCalls == 1 && CCarAI::lastFollower == &follower && CCarAI::lastLeader == &leader);
    CHECK(CCarAI::lastGap == 20.0f);
    CHECK(follower.m_autoPilot.m_nCruiseSpeed == 48); // leader speed + 20% so escorts keep up

    static_assert(ConvoyRuntime::GetFollowerCruiseSpeed(90) == 100);
    static_assert(ConvoyRuntime::GetFollowerCruiseSpeed(255) == 100);
    static_assert(ConvoyRuntime::GetFollowerCruiseSpeed(10) == 12);
    CHECK(ConvoyRuntime::FollowVehicle(&follower, &leader, 20.0f, 255)); // leader speed clamped to 90 first
    CHECK(follower.m_autoPilot.m_nCruiseSpeed == 100);

    // DriveToWaypoint
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!ConvoyRuntime::DriveToWaypoint(nullptr, CVector{1.f,2.f,3.f}, 40));
    CHECK(!ConvoyRuntime::DriveToWaypoint(&follower, CVector{nan,2.f,3.f}, 40));
    CHECK(CCarAI::driveCalls == 0);
    CHECK(CCarAI::lastDrivingStyle == DRIVING_STYLE_UNSET_FOR_TESTS);
    CHECK(ConvoyRuntime::DriveToWaypoint(&follower, CVector{1.f,2.f,3.f}, 255));
    CHECK(follower.m_autoPilot.m_nCruiseSpeed == 90);
    CHECK(CCarAI::lastDrivingStyle == DRIVING_STYLE_STOP_FOR_CARS);
    CHECK(CCarAI::lastDestination.y == 2.f && !CCarAI::lastSetCruise);
    CHECK(ConvoyRuntime::DriveToWaypoint(&follower, CVector{4.f,5.f,6.f}, 1));
    CHECK(follower.m_autoPilot.m_nCruiseSpeed == 8);
    CHECK(CCarAI::driveCalls == 2);

    // HoldVehicle
    CHECK(ConvoyRuntime::HoldVehicle(&follower));
    CHECK(follower.m_autoPilot.m_nCarMission == MISSION_NONE && follower.m_autoPilot.m_nCruiseSpeed == 0);
    CHECK(!ConvoyRuntime::HoldVehicle(nullptr));
    follower.m_pDriver = &player;
    follower.m_autoPilot.SetCruiseSpeed(37);
    follower.m_autoPilot.SetCarMission(MISSION_CRUISE);
    CHECK(!ConvoyRuntime::HoldVehicle(&follower));
    CHECK(follower.m_autoPilot.m_nCruiseSpeed == 37 && follower.m_autoPilot.m_nCarMission == MISSION_CRUISE);
    CPed dead{};
    dead.alive = false;
    follower.m_pDriver = &dead;
    CHECK(!ConvoyRuntime::HoldVehicle(&follower));
    CHECK(!ConvoyRuntime::DriveToWaypoint(&follower, CVector{1.f,2.f,3.f}, 40));
    CHECK(!ConvoyRuntime::FollowVehicle(&follower, &leader, 20.f, 40));
    follower.m_pDriver = &npc;

    // Protect / Release
    CVehicle traffic{};
    traffic.m_pDriver = &npc;
    CHECK(ConvoyRuntime::ProtectVehicle(&traffic) == RANDOM_VEHICLE);
    CHECK(traffic.IsMissionVehicle());
    ConvoyRuntime::ReleaseVehicle(&traffic, RANDOM_VEHICLE, 15);
    CHECK(traffic.GetCreatedBy() == RANDOM_VEHICLE);
    CHECK(traffic.m_autoPilot.m_nCarMission == MISSION_CRUISE && traffic.m_autoPilot.m_nCruiseSpeed == 15);
    CHECK(CCarCtrl::joinRoadCalls == 1);

    CVehicle scripted{};
    scripted.m_nCreatedBy = MISSION_VEHICLE; // already owned by a script: keep it that way
    CHECK(ConvoyRuntime::ProtectVehicle(&scripted) == MISSION_VEHICLE);
    ConvoyRuntime::ReleaseVehicle(&scripted, MISSION_VEHICLE, 0);
    CHECK(scripted.IsMissionVehicle());
    CHECK(scripted.m_autoPilot.m_nCarMission == MISSION_UNSET_FOR_TESTS); // no driver: untouched

    CVehicle taken{};
    taken.m_pDriver = &player;
    ConvoyRuntime::ProtectVehicle(&taken);
    ConvoyRuntime::ReleaseVehicle(&taken, RANDOM_VEHICLE, 15);
    CHECK(taken.GetCreatedBy() == RANDOM_VEHICLE);
    CHECK(taken.m_autoPilot.m_nCarMission == MISSION_UNSET_FOR_TESTS); // player's car: AI not touched
    CHECK(CCarCtrl::joinRoadCalls == 1);
    // LW-002 Living World side: re-targeting releases the previous target's registered
    // reference even though the native function keeps the reference behaviour.
    {
        CCarAI::simulateTargetRefs = true;
        CVehicle first{}, second{}, escort{};
        first.m_pDriver = second.m_pDriver = escort.m_pDriver = &npc;
        CHECK(ConvoyRuntime::FollowVehicle(&escort, &first, 20.0f, 40));
        CHECK(first.registeredRefs == 1);
        CHECK(ConvoyRuntime::FollowVehicle(&escort, &second, 20.0f, 40));
        CHECK(first.registeredRefs == 0);
        CHECK(second.registeredRefs == 1);
        CHECK(ConvoyRuntime::FollowVehicle(&escort, &second, 300.0f, 40));
        CHECK(CCarAI::lastGap == 255.0f); // clamped by Living World before the native call
        CEntity::SafeCleanUpRef(escort.m_autoPilot.m_TargetEntity);
        CCarAI::simulateTargetRefs = false;
    }
    return 0;
}
