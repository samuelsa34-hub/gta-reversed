#include "StdInc.h"
#include "ReservationHooks.h"

#include "ChauffeurBoarding.h"
#include "ConvoyRuntime.h"
#include "SeatSelection.h"
#include "CarEnterExit.h"
#include "TaskComplexEnterCarAsPassenger.h"

#include <array>

namespace livingworld {

bool RequestPlayerBoardAsPassenger(CVehicle* car, CPed* player) {
    // Opt-in debug experiment, not suitable for scripted missions yet.
    if (!car || !player || !player->IsPlayer() || player->bInVehicle
        || CTheScripts::IsPlayerOnAMission()) {
        return false;
    }
    if (!CanBeChauffeured(ConvoyRuntime::Classify(car)) || !car->m_pDriver || car->m_pDriver == player
        || !car->m_pDriver->IsAlive() || car->vehicleFlags.bEngineBroken
        || car->m_nNumGettingIn != 0) {
        return false;
    }

    // Only attempt normal entry while parked and within interaction distance.
    if (car->GetMoveSpeed().SquaredMagnitude2D() > sq(0.02f)
        || (car->GetPosition() - player->GetPosition()).SquaredMagnitude2D() > sq(12.f)) {
        return false;
    }

    const std::array<bool, 3> occupied{
        car->HasPassengerAtSeat(0),
        car->HasPassengerAtSeat(1),
        car->HasPassengerAtSeat(2)
    };
    const int seat = ChoosePassengerSeat(car->m_nMaxPassengers, occupied);
    if (seat < 0) {
        return false;
    }
    const int door = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(car, seat);
    if (door < 0) {
        return false;
    }

    // GTA Reversed owns the task and releases its vehicle reference when it ends.
    player->GetTaskManager().SetTask(
        new CTaskComplexEnterCarAsPassenger{car, door},
        TASK_PRIMARY_PRIMARY
    );
    reservation::NoteTask(player, reservation::Owner::Chauffeur);
    return true; // Task requested, not proof the boarding animation completed.
}

} // namespace livingworld
