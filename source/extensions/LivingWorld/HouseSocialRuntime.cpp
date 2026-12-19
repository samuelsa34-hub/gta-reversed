#include "StdInc.h"
#include "ReservationHooks.h"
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

enum class GateScope { Follower, Guest, Player };

HouseTaskBlock ClassifyHouseTask(CPed* actor, CPlayerPed* player, GateScope scope) {
    if (!actor || !player) return HouseTaskBlock::PlayerUnsafe;
    auto& tasks = actor->GetTaskManager();
    const auto& bridge = SharedChauffeurService();
    const auto& order = SharedHqConvoyOrder();
    // Civilian guests are owned by the guest session, not CJ's group: only
    // CJ's safety and their own task slots matter for them.
    const bool shared = scope != GateScope::Guest;
    return ClassifyIntegratedHouseTask({
        .safePlayer = player->IsAlive() && !player->bInVehicle &&
            player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission(),
        .directorReady = !shared || LivingWorldDirectorDebugModule::HouseContextReady(),
        .transportBusy = shared && (bridge.convoyActive || bridge.service.Active() ||
            order.Pending() || order.Dispatched()),
        .reservedActor = scope == GateScope::Follower &&
            LivingWorldDirectorDebugModule::IsHouseActorReserved(actor),
        .taskSlotsFree = !tasks.GetTaskPrimary(TASK_PRIMARY_PHYSICAL_RESPONSE) &&
            !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_TEMP) &&
            !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_NONTEMP) &&
            !tasks.GetTaskPrimary(TASK_PRIMARY_PRIMARY) &&
            !tasks.GetTaskSecondary(TASK_SECONDARY_ATTACK) &&
            !tasks.GetTaskSecondary(TASK_SECONDARY_DUCK)
    });
}

HouseTaskBlock Report(HouseTaskBlock block, HouseTaskBlock* reason) {
    if (reason) *reason = block;
    return block;
}

} // namespace

HouseTaskBlock CheckGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot) {
    if (!follower || !player || follower == player || CTheScripts::IsPlayerOnAMission()
        || !follower->IsAlive() || follower->bInVehicle || !SameWorldArea(follower, player)
        || !player->GetPlayerGroup().GetMembership().IsFollower(follower)) {
        return HouseTaskBlock::NotEligible;
    }
    if (const auto block = ClassifyHouseTask(follower, player, GateScope::Follower);
        block != HouseTaskBlock::None) {
        return block;
    }
    const CVector target{spot.point[0], spot.point[1], spot.point[2]};
    if (!CanRequestHouseAction(false, true, true,
        (target - follower->GetPosition()).SquaredMagnitude2D(), 45.f) ||
        std::fabs(target.z - follower->GetPosition().z) > 2.5f) {
        return HouseTaskBlock::NotEligible;
    }
    return HouseTaskBlock::None;
}

bool RequestGangHouseActivity(CPed* follower, CPlayerPed* player, const HouseSpot& spot,
                              HouseTaskBlock* reason, reservation::Owner owner) {
    if (Report(CheckGangHouseActivity(follower, player, spot), reason) != HouseTaskBlock::None) {
        return false;
    }
    if (!reservation::TryReserve(follower, owner)) { // LW-024
        Report(HouseTaskBlock::ActorBusy, reason);
        return false;
    }
    auto* const action = MakeIdleAction(spot.type);
    if (!action) {
        Report(HouseTaskBlock::NotEligible, reason);
        return false;
    }
    const CVector target{spot.point[0], spot.point[1], spot.point[2]};
    // Real game-side behavior: follower walks to the marked reachable point
    // and performs a short ambient animation. No collision/props are spawned.
    follower->GetTaskManager().SetTask(new CTaskComplexSequence{
        new CTaskComplexGoToPointAndStandStill{PEDMOVE_WALK, target, 1.25f, 2.f, false, false},
        action
    }, TASK_PRIMARY_PRIMARY);
    reservation::NoteTask(follower, owner);
    return true;
}

bool RequestHomeGuestActivity(CPed* guest, const HouseSpot& spot, int homeArea, reservation::Owner owner) {
    if (!guest || !guest->IsAlive() || guest->bInVehicle || CTheScripts::IsPlayerOnAMission()
        || static_cast<int>(guest->GetAreaCode()) != homeArea
        || ClassifyHouseTask(guest, FindPlayerPed(), GateScope::Guest) != HouseTaskBlock::None) {
        return false;
    }
    const CVector target{spot.point[0], spot.point[1], spot.point[2]};
    if (!CanRequestHouseAction(false, true, true,
        (target - guest->GetPosition()).SquaredMagnitude2D(), 115.f)
        || std::fabs(target.z - guest->GetPosition().z) > 25.f) {
        return false;
    }
    if (!reservation::TryReserve(guest, owner)) return false; // LW-024
    auto* const action = MakeIdleAction(spot.type);
    if (!action) return false;
    guest->GetTaskManager().SetTask(new CTaskComplexSequence{
        new CTaskComplexGoToPointAndStandStill{PEDMOVE_WALK, target, 1.25f, 2.f, false, false},
        action
    }, TASK_PRIMARY_PRIMARY);
    reservation::NoteTask(guest, owner);
    return true;
}

bool RequestPlayerHouseActivity(CPlayerPed* player, const HouseSpot& spot, HouseTaskBlock* reason) {
    Report(HouseTaskBlock::PlayerUnsafe, reason);
    if (!player || !player->IsAlive() || player->bInVehicle
        || CTheScripts::IsPlayerOnAMission()) return false;
    if (Report(ClassifyHouseTask(player, player, GateScope::Player), reason) != HouseTaskBlock::None) {
        return false;
    }
    const CVector target{spot.point[0], spot.point[1], spot.point[2]};
    if (!CanRequestHouseAction(false, true, true,
        (target - player->GetPosition()).SquaredMagnitude2D(), 3.f) ||
        std::fabs(target.z - player->GetPosition().z) > 1.5f) {
        Report(HouseTaskBlock::NotEligible, reason);
        return false;
    }
    auto* action = MakeIdleAction(spot.type);
    if (!action) return false;
    player->GetTaskManager().SetTask(action, TASK_PRIMARY_PRIMARY);
    reservation::NoteTask(player, reservation::Owner::House);
    Report(HouseTaskBlock::None, reason);
    return true;
}

} // namespace livingworld
