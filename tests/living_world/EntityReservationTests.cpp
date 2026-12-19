#include "../../source/extensions/LivingWorld/EntityReservations.h"
#include <algorithm>
#include <iostream>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while (false)

namespace {
struct Thing { int registered{}; };
struct Task { int type{}; };

// Registered references like GTA's: slot addresses, nulled when the entity dies.
struct Refs {
    static inline std::vector<Thing**> slots{};
    static void Register(Thing*& e) { if (e) { ++e->registered; slots.push_back(&e); } }
    static void CleanUp(Thing*& e) {
        if (!e) return;
        --e->registered;
        slots.erase(std::remove(slots.begin(), slots.end(), &e), slots.end());
    }
    static void Destroy(Thing* e) {
        for (auto it = slots.begin(); it != slots.end();) {
            if (**it == e) { **it = nullptr; --e->registered; it = slots.erase(it); } else ++it;
        }
    }
};
} // namespace

int main() {
    using namespace livingworld::reservation;
    ReservationTable<Thing, Refs, 4> table{};
    Thing a{}, b{}, c{}, d{}, e{};

    CHECK(table.Reserve(&a, Owner::Convoy) == Result::Reserved && a.registered == 1);
    CHECK(table.Reserve(&a, Owner::Convoy) == Result::AlreadyOwned && a.registered == 1);
    CHECK(table.Reserve(&a, Owner::Workshop) == Result::Busy);      // never two owners
    CHECK(!table.Allowed(&a, Owner::Workshop) && table.Allowed(&a, Owner::Convoy) && table.Allowed(&b, Owner::Workshop));
    CHECK(table.OwnerOf(&a) == Owner::Convoy && table.OwnerOf(&b) == Owner::None);
    CHECK(!table.Release(&a, Owner::Workshop) && table.OwnerOf(&a) == Owner::Convoy); // only the owner releases
    CHECK(table.Release(&a, Owner::Convoy) && a.registered == 0 && table.OwnerOf(&a) == Owner::None);
    CHECK(table.Reserve(nullptr, Owner::Convoy) == Result::Invalid && table.Reserve(&a, Owner::None) == Result::Invalid);

    // Capacity, destruction by the game, ReleaseAll.
    CHECK(Granted(table.Reserve(&a, Owner::Guests)) && Granted(table.Reserve(&b, Owner::Guests)));
    CHECK(Granted(table.Reserve(&c, Owner::Director)) && Granted(table.Reserve(&d, Owner::Convoy)));
    CHECK(table.Reserve(&e, Owner::Convoy) == Result::Full);
    Refs::Destroy(&c);                                   // entity deleted by GTA: slot frees itself
    CHECK(table.OwnerOf(&c) == Owner::None && table.Count() == 3);
    CHECK(table.Reserve(&e, Owner::Convoy) == Result::Reserved);
    CHECK(table.ReleaseAll(Owner::Guests) == 2 && a.registered == 0 && b.registered == 0);
    CHECK(table.Count(Owner::Convoy) == 2);
    table.ClearAll();
    CHECK(table.Count() == 0 && d.registered == 0 && e.registered == 0 && Refs::slots.empty());

    // Task ledger: only tasks still exactly as issued are cancelled.
    TaskLedger<Thing, Task, Refs, 4> ledger{};
    Task t1{1}, t2{2}, t3{3};
    CHECK(ledger.Note(&a, Owner::House, &t1, 1) && ledger.Note(&b, Owner::Director, &t2, 2));
    CHECK(ledger.Note(&a, Owner::House, &t3, 3) && ledger.Count() == 2 && a.registered == 1); // replaced, one slot
    Refs::Destroy(&b);                                   // ped died: record vanishes
    std::vector<const Task*> aborted;
    const auto current = [&](Thing* ped) -> const Task* { return ped == &a ? &t3 : nullptr; };
    auto summary = ledger.CancelAll([&](Thing* ped, const Task* task, int type) {
        if (current(ped) != task || task->type != type) return CancelResult::NotOurs; // native task now
        aborted.push_back(task);
        return CancelResult::Aborted;
    });
    CHECK(summary.aborted == 1 && summary.refused == 0 && aborted.size() == 1 && aborted[0] == &t3);
    CHECK(ledger.Count() == 0 && a.registered == 0);
    CHECK(ledger.Note(&a, Owner::House, &t1, 1));
    summary = ledger.CancelAll([](Thing*, const Task*, int) { return CancelResult::NotOurs; });
    CHECK(summary.notOurs == 1 && ledger.Count() == 0 && a.registered == 0);

    // LW-027: a task that refuses an urgent abort stays recorded for a retry.
    CHECK(ledger.Note(&a, Owner::Director, &t1, 1));
    int attempts = 0;
    summary = ledger.CancelAll([&](Thing*, const Task*, int) { return ++attempts < 2 ? CancelResult::Refused : CancelResult::Aborted; });
    CHECK(summary.refused == 1 && ledger.Count() == 1);
    summary = ledger.CancelAll([&](Thing*, const Task*, int) { return ++attempts < 2 ? CancelResult::Refused : CancelResult::Aborted; });
    CHECK(summary.refused == 0 && summary.aborted == 1 && ledger.Count() == 0);

    // LW-024: the sweep ends task leases when the issued task is no longer running.
    CHECK(ledger.Note(&a, Owner::Director, &t1, 1) && ledger.Note(&b, Owner::Guests, &t2, 2));
    std::vector<Owner> finished;
    bool aRunning = true;
    CHECK(ledger.Sweep([&](Thing* ped, const Task*, int) { return ped == &a ? aRunning : true; },
                       [&](Thing*, Owner o) { finished.push_back(o); }) == 0);
    aRunning = false;
    CHECK(ledger.Sweep([&](Thing* ped, const Task*, int) { return ped == &a ? aRunning : true; },
                       [&](Thing*, Owner o) { finished.push_back(o); }) == 1);
    CHECK(finished.size() == 1 && finished[0] == Owner::Director && ledger.Count() == 1);
    CHECK(IsTaskLease(Owner::Director) && IsTaskLease(Owner::House) && IsTaskLease(Owner::Chauffeur));
    CHECK(!IsTaskLease(Owner::Guests) && !IsTaskLease(Owner::Convoy) && !IsTaskLease(Owner::Workshop));
    ledger.ClearAll();
    CHECK(!ledger.Note(nullptr, Owner::House, &t1, 1) && !ledger.Note(&a, Owner::None, &t1, 1));
    CHECK(OwnerName(Owner::Workshop) == "vehicle workshop");

    std::cout << "entity reservation tests passed\n";
    return 0;
}
