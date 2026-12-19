#include "StdInc.h"

#include "EntityReservationsGame.h"
#include "ReservationHooks.h"

namespace livingworld::reservation {

void GameRefs::Register(CEntity*& entity) { CEntity::SafeRegisterRef(entity); }
void GameRefs::CleanUp(CEntity*& entity) { CEntity::SafeCleanUpRef(entity); }
void GameRefs::Register(CPed*& ped) { CEntity::SafeRegisterRef(ped); }
void GameRefs::CleanUp(CPed*& ped) { CEntity::SafeCleanUpRef(ped); }

EntityTable& Entities() {
    static EntityTable table{};
    return table;
}

IssuedTaskLedger& IssuedTasks() {
    static IssuedTaskLedger ledger{};
    return ledger;
}

void NoteIssuedTask(CPed* ped, Owner owner) {
    if (!ped) {
        return;
    }
    if (const auto* task = ped->GetTaskManager().GetTaskPrimary(TASK_PRIMARY_PRIMARY)) {
        IssuedTasks().Note(ped, owner, task, static_cast<int>(task->GetTaskType()));
    }
}

std::size_t CancelIssuedTasks() {
    return IssuedTasks().CancelAll([](CPed* ped, const CTask* issued, int type) {
        auto& tasks = ped->GetTaskManager();
        auto* current = tasks.GetTaskPrimary(TASK_PRIMARY_PRIMARY);
        // Only the very task Living World gave, still running in the same slot.
        if (!current || current != issued || static_cast<int>(current->GetTaskType()) != type) {
            return false;
        }
        if (!current->MakeAbortable(ped, ABORT_PRIORITY_URGENT, nullptr)) {
            return false;
        }
        tasks.SetTask(nullptr, TASK_PRIMARY_PRIMARY);
        return true;
    });
}

namespace {
bool ReservationVehicleHook(CVehicle* vehicle, Owner owner, Op op) {
    CEntity* entity = vehicle;
    switch (op) {
    case Op::Reserve: return Granted(Entities().Reserve(entity, owner));
    case Op::Release: return Entities().Release(entity, owner);
    case Op::Query: return Entities().Allowed(entity, owner);
    }
    return false;
}

bool ReservationPedHook(CPed* ped, Owner owner, Op op) {
    CEntity* entity = ped;
    switch (op) {
    case Op::Reserve: return Granted(Entities().Reserve(entity, owner));
    case Op::Release: return Entities().Release(entity, owner);
    case Op::Query: return Entities().Allowed(entity, owner);
    }
    return false;
}

const bool s_ReservationHooksInstalled = [] {
    auto& hooks = ActiveHooks();
    hooks.vehicle = &ReservationVehicleHook;
    hooks.ped = &ReservationPedHook;
    hooks.noteTask = &NoteIssuedTask;
    return true;
}();
} // namespace

void ReleaseOwner(Owner owner) {
    Entities().ReleaseAll(owner);
    IssuedTasks().Forget(owner);
}

void ResetAll() {
    Entities().ClearAll();
    IssuedTasks().ClearAll();
}

} // namespace livingworld::reservation
