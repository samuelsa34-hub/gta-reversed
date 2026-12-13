#include "StdInc.h"
#include "HouseSocialRuntime.h"
#include "HouseTaskGate.h"
#include "ChauffeurService.h"
#include "HqConvoyOrder.h"
#include "toolsmenu/DebugModules/LivingWorldDirectorDebugModule.h"
#include "TaskManager.h"
#include "PlayerPed.h"
#include "TaskComplexGoToPointAndStandStill.h"
#include "TaskComplexSequence.h"
#include "TaskSimpleChat.h"
#include "TaskSimpleLookAbout.h"
#include "TaskSimpleStandStill.h"
#include "TaskComplexSitDownThenIdleThenStandUp.h"
#include <cmath>

namespace livingworld {
namespace {

CTask* MakeIdleAction(HouseStation type) {
    switch (type) {
    case HouseStation::Lounge:
    case HouseStation::Kitchen:
    case HouseStation::Music:
        return new CTaskSimpleChat{8'000};
    case HouseStation::Television:
    case HouseStation::VideoGames:
    case HouseStation::Computer:
        return new CTaskSimpleLookAbout{8'000};
    case HouseStation::Fitness:
        return new CTaskSimpleStandStill{8'000, false, true};
    case HouseStation::Barbecue:
    case HouseStation::DiningRoom:
    case HouseStation::ExecutiveMeeting:
    case HouseStation::LieutenantOffice:
    case HouseStation::Terrace:
        return new CTaskSimpleChat{8'000};
    case HouseStation::PoolLoungers:
    case HouseStation::Sofa:
    case HouseStation::Cinema:
        return new CTaskComplexSitDownThenIdleThenStandUp{8'000, false, false};
    case HouseStation::Pool:
    case HouseStation::BallGames:
    case HouseStation::Bedroom:
    case HouseStation::GarageShowroom:
    case HouseStation::PetPlay:
    case HouseStation::Sauna:
    case HouseStation::Spa:
    case HouseStation::GuestSuite:
    case HouseStation::PrivateSuite:
        // Context only. No pool physics, sex animation, cinema, or sleep system.
        return new CTaskSimpleLookAbout{8'000};
    }
    return nullptr;
}

bool SameWorldArea(const CPed* ped, const CPed* player) {
    return ped->GetAreaCode() == player->GetAreaCode();
}

bool IntegratedHouseTaskAllowed(CPed* actor, CPlayerPed* player, bool follower) {
    if (!actor || !player) return false;
    auto& tasks = actor->GetTaskManager();
    const auto& bridge = SharedChauffeurService();
    const auto& order = SharedHqConvoyOrder();
    return CanRequestIntegratedHouseTask({
        .safePlayer = player->IsAlive() && !player->bInVehicle &&
            player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission(),
        .directorReady = !follower || LivingWorldDirectorDebugModule::HouseContextReady(),
        .transportBusy = follower && (bridge.convoyRegistered || bridge.service.Active() ||
            order.Pending() || order.Dispatched()),
        .reservedActor = follower && LivingWorldDirectorDebugModule::IsHouseActorReserved(actor),
        .taskSlotsFree = !tasks.GetTaskPrimary(TASK_PRIMARY_PHYSICAL_RESPONSE) &&
            !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_TEMP) &&
            !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_NONTEMP) &&
            !tasks.GetTaskPrimary(TASK_PRIMARY_PRIMARY) &&
            !tasks.GetTaskSecondary(TASK_SECONDARY_ATTACK) &&
            !tasks.GetTaskSecondary(TASK_SECONDARY_DUCK)
    });
}

} // namespace

bool RequestGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot) {
    if (!follower || !player || follower == player || CTheScripts::IsPlayerOnAMission()
        || !follower->IsAlive() || follower->bInVehicle || !SameWorldArea(follower, player)
        || !player->GetPlayerGroup().GetMembership().IsFollower(follower)
        || !IntegratedHouseTaskAllowed(follower, player, true)) {
        return false;
    }
    const CVector target{spot.point[0], spot.point[1], spot.point[2]};
    if (!CanRequestHouseAction(false, true, true,
        (target - follower->GetPosition()).SquaredMagnitude2D(), 45.f) ||
        std::fabs(target.z - follower->GetPosition().z) > 2.5f) {
        return false;
    }
    auto* const action = MakeIdleAction(spot.type);
    if (!action) return false;

    // Real game-side behavior: follower walks to the marked reachable point
    // and performs a short ambient animation. No collision/props are spawned.
    follower->GetTaskManager().SetTask(new CTaskComplexSequence{
        new CTaskComplexGoToPointAndStandStill{PEDMOVE_WALK, target, 1.25f, 2.f, false, false},
        action
    }, TASK_PRIMARY_PRIMARY);
    return true;
}

bool RequestHomeGuestActivity(CPed* guest, const HouseSpot& spot, int homeArea) {
    if (!guest || !guest->IsAlive() || guest->bInVehicle || CTheScripts::IsPlayerOnAMission()
        || static_cast<int>(guest->GetAreaCode()) != homeArea
        || !IntegratedHouseTaskAllowed(guest, FindPlayerPed(), false)) {
        return false;
    }
    const CVector target{spot.point[0], spot.point[1], spot.point[2]};
    if (!CanRequestHouseAction(false, true, true,
        (target - guest->GetPosition()).SquaredMagnitude2D(), 115.f)
        || std::fabs(target.z - guest->GetPosition().z) > 25.f) {
        return false;
    }
    auto* const action = MakeIdleAction(spot.type);
    if (!action) return false;
    guest->GetTaskManager().SetTask(new CTaskComplexSequence{
        new CTaskComplexGoToPointAndStandStill{PEDMOVE_WALK, target, 1.25f, 2.f, false, false},
        action
    }, TASK_PRIMARY_PRIMARY);
    return true;
}

bool RequestPlayerHouseActivity(CPlayerPed* player, const HouseSpot& spot) {
    if (!player || !player->IsAlive() || player->bInVehicle
        || CTheScripts::IsPlayerOnAMission() ||
        !IntegratedHouseTaskAllowed(player, player, false) ||
        !LivingWorldDirectorDebugModule::HouseContextReady() ||
        SharedChauffeurService().service.Active() || SharedHqConvoyOrder().Pending() ||
        SharedHqConvoyOrder().Dispatched()) return false;
    const CVector target{spot.point[0], spot.point[1], spot.point[2]};
    if (!CanRequestHouseAction(false, true, true,
        (target - player->GetPosition()).SquaredMagnitude2D(), 3.f) ||
        std::fabs(target.z - player->GetPosition().z) > 1.5f) {
        return false;
    }
    auto* action = MakeIdleAction(spot.type);
    if (!action) return false;
    player->GetTaskManager().SetTask(action, TASK_PRIMARY_PRIMARY);
    return true;
}

} // namespace livingworld
