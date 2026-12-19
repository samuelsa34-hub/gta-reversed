#pragma once

// Game instantiation of the central reservation table and task ledger.

#include "EntityReservations.h"

class CEntity;
class CPed;
class CTask;

namespace livingworld::reservation {

struct GameRefs {
    static void Register(CEntity*& entity);
    static void CleanUp(CEntity*& entity);
    static void Register(CPed*& ped);
    static void CleanUp(CPed*& ped);
};

using EntityTable = ReservationTable<CEntity, GameRefs, 192>;
using IssuedTaskLedger = TaskLedger<CPed, CTask, GameRefs, 96>;

EntityTable& Entities();
IssuedTaskLedger& IssuedTasks();

//! Record a primary task Living World just gave (call right after SetTask).
void NoteIssuedTask(CPed* ped, Owner owner);  // reads the ped's current primary task

//! Original mission started: abort only tasks still exactly as Living World issued them.
//! Refused aborts stay recorded so the runtime can retry them (LW-027).
CancelSummary CancelIssuedTasks();
//! Every tick: forget finished tasks and end their task leases (LW-024, LW-027).
std::size_t SweepIssuedTasks();
//! Release everything owned by one module (module destroyed or recreated).
void ReleaseOwner(Owner owner);
//! World reset: drop every reservation and task record.
void ResetAll();

} // namespace livingworld::reservation
