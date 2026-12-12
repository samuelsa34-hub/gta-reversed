#include "stubs/StdInc.h"
#include "stubs/CarAI.h"
#include "../../source/extensions/LivingWorld/ConvoyManager.h"
#include <iostream>
#include <limits>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at line " << __LINE__ << "\n"; return 1; } } while (false)

int main() {
    using livingworld::ConvoyManager;
    CVehicle lead{}, first{}, second{}, third{}, fourth{}, extra{};
    lead.m_pDriver = &lead;
    first.m_pDriver = &first;
    second.m_pDriver = &second;
    third.m_pDriver = &third;
    fourth.m_pDriver = &fourth;
    extra.m_pDriver = &extra;

    {
        ConvoyManager convoy;
        CHECK(!convoy.DriveToWaypoint(CVector{10, 20, 0}));
        CHECK(!convoy.AddVehicle(nullptr));
        CHECK(convoy.AddVehicle(&lead));
        CHECK(convoy.Contains(&lead));
        CHECK(!convoy.Contains(&extra));
        CHECK(!convoy.Contains(nullptr));
        CHECK(!convoy.AddVehicle(&lead));
        CHECK(convoy.AddVehicle(&first));
        CHECK(convoy.AddVehicle(&second));
        CHECK(convoy.AddVehicle(&third));
        CHECK(convoy.AddVehicle(&fourth));
        CHECK(!convoy.AddVehicle(&extra));
        CHECK(convoy.GetVehicleCount() == 5);
        CHECK(convoy.GetLeader() == &lead);
        CHECK(lead.registeredRefs == 1 && fourth.registeredRefs == 1);
        CHECK(!convoy.IsMoving());

        first.m_pDriver = nullptr;
        CHECK(!convoy.DriveToWaypoint(CVector{20, 0, 0}));
        first.m_pDriver = &first;
        CHECK(!convoy.DriveToWaypoint(CVector{std::numeric_limits<float>::quiet_NaN(), 0, 0}));
        CHECK(CCarAI::driveCalls == 0);
        CHECK(convoy.DriveToWaypoint(CVector{100, 200, 0}, 45));
        CHECK(convoy.IsMoving());
        CHECK(convoy.GetTripState() == livingworld::TripState::EnRoute);
        CHECK(convoy.UpdateTrip(true, true) == livingworld::TripState::EnRoute);
        CHECK(CCarAI::driveCalls == 1);
        CHECK(CCarAI::followCalls == 4);
        CHECK(CCarAI::lastFollower == &fourth);
        CHECK(CCarAI::lastLeader == &lead);
        CHECK(CCarAI::lastGap == 46.0f);
        CHECK(!convoy.AddVehicle(&extra));
        CHECK(convoy.Regroup());
        CHECK(CCarAI::followCalls == 8);
        CHECK(convoy.RecoverEscorts(1000) == 0);
        first.position.x = 150.0f;
        CHECK(convoy.RecoverEscorts(3000) == 0); // Five-second cooldown.
        CHECK(convoy.RecoverEscorts(6000) == 1);
        CHECK(CCarAI::followCalls == 9);
        CHECK(convoy.GetAutoRecoveryCount() == 1);
        CHECK(convoy.RecoverEscorts(6001) == 0);
        first.position.x = 0.0f;
        CHECK(convoy.RecoverEscorts(12000) == 0);
        CHECK(convoy.Hold());
        CHECK(convoy.RecoverEscorts(20000) == 0); // Not moving: no AI spam.
        CHECK(!convoy.IsMoving());
        CHECK(lead.m_autoPilot.mission == MISSION_NONE);
        CHECK(!convoy.Regroup());
        CHECK(convoy.GetTripState() == livingworld::TripState::Interrupted);
        convoy.Clear();
        CHECK(convoy.GetTripState() == livingworld::TripState::Idle);
        CHECK(convoy.GetAutoRecoveryCount() == 0);
        CHECK(convoy.GetVehicleCount() == 0);
        CHECK(lead.registeredRefs == 0 && fourth.registeredRefs == 0);
    }

    {
        ConvoyManager convoy;
        CHECK(convoy.AddVehicle(&lead));
        CHECK(lead.registeredRefs == 1);
    }
    CHECK(lead.registeredRefs == 0);
    return 0;
}
