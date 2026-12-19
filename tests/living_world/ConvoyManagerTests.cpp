#include "stubs/StdInc.h"
#include "stubs/CarAI.h"
#include "stubs/Entity.h"
#include "../../source/extensions/LivingWorld/ConvoyManager.h"
#include "../../source/extensions/LivingWorld/ReservationHooks.h"
#include <iostream>
#include <limits>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at line " << __LINE__ << "\n"; return 1; } } while (false)

int main() {
    using livingworld::ConvoyManager;
    CPed npc{};
    CVehicle lead{}, first{}, second{}, third{}, fourth{}, extra{};
    for (auto* v : {&lead, &first, &second, &third, &fourth, &extra}) {
        v->m_pDriver = &npc;
        v->m_autoPilot.m_nCruiseSpeed = 12;
    }

    {
        ConvoyManager convoy;
        CHECK(!convoy.DriveToWaypoint(CVector{10, 20, 0}));
        CHECK(!convoy.AddVehicle(nullptr));
        CHECK(convoy.AddVehicle(&lead));
        CHECK(lead.IsMissionVehicle()); // protected from being streamed out
        CHECK(convoy.Contains(&lead));
        CHECK(!convoy.Contains(&extra));
        CHECK(!convoy.Contains(nullptr));
        CHECK(!convoy.AddVehicle(&lead));
        CHECK(convoy.AddVehicle(&first));
        CHECK(convoy.AddVehicle(&second));
        CHECK(convoy.AddVehicle(&third));
        CHECK(convoy.AddVehicle(&fourth));
        CHECK(!convoy.AddVehicle(&extra));
        CHECK(!extra.IsMissionVehicle());
        CHECK(convoy.GetVehicleCount() == 5);
        CHECK(convoy.GetLeader() == &lead);
        CHECK(lead.registeredRefs == 1 && fourth.registeredRefs == 1);
        CHECK(!convoy.IsMoving());

        first.m_pDriver = nullptr;
        CHECK(!convoy.DriveToWaypoint(CVector{20, 0, 0}));
        first.m_pDriver = &npc;
        CPed dead{};
        dead.alive = false;
        first.m_pDriver = &dead;
        CHECK(!convoy.DriveToWaypoint(CVector{20, 0, 0}));
        first.m_pDriver = &npc;
        CHECK(!convoy.DriveToWaypoint(CVector{std::numeric_limits<float>::quiet_NaN(), 0, 0}));
        CHECK(CCarAI::driveCalls == 0);
        CHECK(convoy.DriveToWaypoint(CVector{100, 200, 0}, 45));
        CHECK(convoy.IsMoving());
        CHECK(convoy.GetTripState() == livingworld::TripState::EnRoute);
        CHECK(convoy.GetSecurityReport().total == 4);
        CHECK(convoy.GetSecurityReport().close == 4);
        first.position.x = 100.f;
        CHECK(convoy.GetSecurityReport().distant == 1);
        first.position.x = 0.f;
        npc.alive = false;
        CHECK(convoy.GetSecurityReport().missing == 4);
        npc.alive = true;
        CHECK(convoy.UpdateTrip(true, true) == livingworld::TripState::EnRoute);
        CHECK(CCarAI::driveCalls == 1);
        CHECK(CCarAI::followCalls == 4);
        CHECK(CCarAI::lastFollower == &fourth);
        CHECK(CCarAI::lastLeader == &lead);
        CHECK(CCarAI::lastGap == 46.0f);
        CHECK(lead.m_autoPilot.m_nCruiseSpeed == 45);
        CHECK(fourth.m_autoPilot.m_nCruiseSpeed == 54); // escorts faster than leader
        CHECK(!convoy.AddVehicle(&extra));

        CHECK(convoy.Regroup());
        CHECK(CCarAI::followCalls == 8);
        CHECK(CCarAI::driveCalls == 2); // regroup re-sends the destination to the leader
        CHECK(CCarAI::lastDestination.y == 200.0f);

        CHECK(convoy.RecoverEscorts(1000) == 0);
        first.position.x = 150.0f;
        CHECK(convoy.RecoverEscorts(3000) == 0); // Five-second cooldown.
        CHECK(convoy.RecoverEscorts(6000) == 1);
        CHECK(CCarAI::followCalls == 9);
        CHECK(first.m_autoPilot.m_nCruiseSpeed == 54); // recovery keeps the escort speed boost
        CHECK(convoy.GetAutoRecoveryCount() == 1);
        CHECK(convoy.RecoverEscorts(6001) == 0);
        first.position.x = 0.0f;
        CHECK(convoy.RecoverEscorts(12000) == 0);

        // A follower is destroyed by the game: no hole, convoy keeps working.
        CEntity::DestroyForTests(&second);
        convoy.Update();
        CHECK(convoy.GetVehicleCount() == 4);
        CHECK(convoy.IsMoving());
        CHECK(convoy.GetLeader() == &lead);
        CHECK(convoy.Regroup());

        // The leader is destroyed: next car takes the lead and gets the destination.
        const int drivesBefore = CCarAI::driveCalls;
        CEntity::DestroyForTests(&lead);
        convoy.Update();
        CHECK(convoy.GetVehicleCount() == 3);
        CHECK(convoy.GetLeader() == &first);
        CHECK(convoy.IsMoving());
        CHECK(CCarAI::driveCalls == drivesBefore + 1);
        CHECK(CCarAI::lastLeader == &first);
        // References were moved to the new slots, so destroying a moved car still nulls it.
        CHECK(first.registeredRefs == 1 && fourth.registeredRefs == 1);
        CEntity::DestroyForTests(&fourth);
        convoy.Update();
        CHECK(convoy.GetVehicleCount() == 2);
        CHECK(!convoy.Contains(&fourth));

        CHECK(convoy.Hold());
        CHECK(convoy.RecoverEscorts(20000) == 0); // Not moving: no AI spam.
        CHECK(!convoy.IsMoving());
        CHECK(first.m_autoPilot.m_nCarMission == MISSION_NONE);
        CHECK(!convoy.Regroup());
        CHECK(convoy.GetTripState() == livingworld::TripState::Interrupted);

        convoy.Clear();
        CHECK(convoy.GetTripState() == livingworld::TripState::Idle);
        CHECK(convoy.GetAutoRecoveryCount() == 0);
        CHECK(convoy.GetVehicleCount() == 0);
        CHECK(first.registeredRefs == 0 && third.registeredRefs == 0);
        // Released back to traffic with their original state.
        CHECK(first.GetCreatedBy() == RANDOM_VEHICLE && third.GetCreatedBy() == RANDOM_VEHICLE);
        CHECK(first.m_autoPilot.m_nCarMission == MISSION_CRUISE);
        CHECK(third.m_autoPilot.m_nCruiseSpeed == 12);
        CHECK(CEntity::s_Refs.empty());
    }

    {
        // Arrival is measured on the current leader, even after a promotion.
        ConvoyManager convoy;
        CVehicle a{}, b{};
        a.m_pDriver = &npc;
        b.m_pDriver = &npc;
        CHECK(convoy.AddVehicle(&a) && convoy.AddVehicle(&b));
        CHECK(convoy.DriveToWaypoint(CVector{500, 0, 0}, 40));
        CEntity::DestroyForTests(&a);
        convoy.Update();
        CHECK(convoy.GetLeader() == &b);
        b.position = CVector{495, 5, 0};
        CHECK(convoy.UpdateTrip(true, true) == livingworld::TripState::Arrived);
        CHECK(!convoy.IsMoving());
        convoy.Clear();
    }

    {
        // Service legs use the same registered leader but do not require CJ aboard.
        ConvoyManager convoy;
        CVehicle car{}, escort{};
        car.m_pDriver = &npc;
        escort.m_pDriver = &npc;
        CHECK(!convoy.MarkStoppedServiceArrival());
        CHECK(convoy.AddVehicle(&car));
        CHECK(!convoy.MarkStoppedServiceArrival());
        CHECK(convoy.DriveToWaypoint(CVector{20, 0, 0}, 20));
        CHECK(!convoy.MarkStoppedServiceArrival());
        CHECK(convoy.Hold());
        CHECK(convoy.MarkStoppedServiceArrival());
        CHECK(convoy.GetTripState() == livingworld::TripState::Arrived);
        CHECK(!convoy.MarkStoppedServiceArrival());
        CHECK(convoy.AddVehicle(&escort));
        CHECK(convoy.DriveToWaypoint(CVector{20, 0, 0}, 20));
        CHECK(convoy.Hold());
        CHECK(!convoy.MarkStoppedServiceArrival());
        convoy.Clear();
    }

    {
        ConvoyManager convoy;
        CHECK(convoy.AddVehicle(&extra));
        CHECK(extra.registeredRefs == 1);
        CEntity::DestroyForTests(&extra);
        convoy.Update();
        CHECK(convoy.GetVehicleCount() == 0);
        CHECK(!convoy.IsMoving());
    }

    {
        ConvoyManager convoy;
        third.m_nCreatedBy = RANDOM_VEHICLE;
        CHECK(convoy.AddVehicle(&third));
        CHECK(third.registeredRefs == 1);
    }
    CHECK(third.registeredRefs == 0); // destructor releases
    CHECK(third.GetCreatedBy() == RANDOM_VEHICLE);
    CHECK(CEntity::s_Refs.empty());
    {
        // Aircraft, boats, trains and trailers never join a road convoy.
        ConvoyManager convoy;
        CVehicle heli{}, boat{}, bike{}, car{};
        for (auto* v : {&heli, &boat, &bike, &car}) v->m_pDriver = &npc;
        heli.m_nVehicleSubType = 3;                       // CHeli is a CAutomobile sub-type
        boat.m_nVehicleType = boat.m_nVehicleSubType = 5;
        bike.m_nVehicleType = bike.m_nVehicleSubType = 9;
        CHECK(!convoy.AddVehicle(&heli));
        CHECK(!heli.IsMissionVehicle());                  // not protected when refused
        CHECK(!convoy.AddVehicle(&boat));
        CHECK(convoy.AddVehicle(&car));
        CHECK(!convoy.AddVehicle(&heli));                 // not as an escort either
        CHECK(convoy.AddVehicle(&bike));                  // motorbike escort is fine
        CHECK(convoy.GetVehicleCount() == 2);
        convoy.Clear();
    }
    // Central reservation: a vehicle owned by another Living World module (e.g. a
    // workshop car holding cargo) is refused; releasing the convoy releases it.
    {
        using namespace livingworld::reservation;
        static CVehicle* busy{};
        static int reserved{}, released{};
        ActiveHooks().vehicle = [](CVehicle* v, Owner o, Op op) {
            if (o != Owner::Convoy) return false;
            if (op == Op::Reserve) { if (v == busy) return false; ++reserved; return true; }
            if (op == Op::Release) { ++released; return true; }
            return v != busy;
        };
        CVehicle mine{}, taken{};
        mine.m_pDriver = taken.m_pDriver = &npc;
        busy = &taken;
        livingworld::ConvoyManager convoy{};
        CHECK(convoy.AddVehicle(&mine));
        CHECK(!convoy.AddVehicle(&taken));
        CHECK(convoy.GetVehicleCount() == 1 && reserved == 1);
        convoy.Clear();
        CHECK(released == 1);
        ActiveHooks() = Hooks{};
    }

    return 0;
}
