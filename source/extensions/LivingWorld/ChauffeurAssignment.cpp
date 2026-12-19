#include "StdInc.h"
#include "ReservationHooks.h"

#include "ChauffeurAssignment.h"
#include "ConvoyRuntime.h"
#include "DriverAssignmentPolicy.h"
#include "PlayerPed.h"
#include "TaskComplexEnterCarAsDriver.h"
#include "TaskComplexSequence.h"
#include "TaskSimpleCarDrive.h"

namespace livingworld {

bool RequestFollowerAsDriver(CVehicle* car, CPed* follower, CPlayerPed* player) {
    if (!car || !follower || !player || !player->IsPlayer() || follower == player) {
        return false;
    }

    const DriverAssignmentEligibility e{
        .automobile = CanBeChauffeured(ConvoyRuntime::Classify(car)),
        .empty = !car->m_pDriver && car->m_nNumPassengers == 0 && car->m_nNumGettingIn == 0,
        .stopped = car->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f),
        .healthy = !car->vehicleFlags.bEngineBroken,
        .recruitedFollower = player->GetPlayerGroup().GetMembership().IsFollower(follower),
        .followerAvailable = follower->IsAlive() && !follower->bInVehicle,
        .playerOnFoot = !player->bInVehicle,
        .missionActive = CTheScripts::IsPlayerOnAMission(),
        .carToPlayerDistSq = (car->GetPosition() - player->GetPosition()).SquaredMagnitude2D(),
        .followerToCarDistSq = (follower->GetPosition() - car->GetPosition()).SquaredMagnitude2D()
    };
    if (!CanRequestDriverAssignment(e)) {
        return false;
    }
    if (!reservation::TryReserve(follower, reservation::Owner::Chauffeur)) { // LW-024
        return false;
    }

    // Mirrors an existing GTA Reversed group task pattern.
    // The game owns the sequence after SetTask. Group AI may supersede this
    // request, so do not mark the driver as "ready" until boarding completes.
    follower->GetTaskManager().SetTask(
        new CTaskComplexSequence{
            new CTaskComplexEnterCarAsDriver{car},
            new CTaskSimpleCarDrive{car}
        },
        TASK_PRIMARY_PRIMARY
    );
    reservation::NoteTask(follower, reservation::Owner::Chauffeur);
    return true;
}

} // namespace livingworld
