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
    const auto n = ledger.CancelAll([&](Thing* ped, const Task* task, int type) {
        if (current(ped) != task || task->type != type) return false; // native task now: untouched
        aborted.push_back(task);
        return true;
    });
    CHECK(n == 1 && aborted.size() == 1 && aborted[0] == &t3);
    CHECK(ledger.Count() == 0 && a.registered == 0);
    CHECK(ledger.Note(&a, Owner::House, &t1, 1));
    const auto none = ledger.CancelAll([](Thing*, const Task*, int) { return false; }); // replaced by a native task
    CHECK(none == 0 && ledger.Count() == 0 && a.registered == 0);
    CHECK(!ledger.Note(nullptr, Owner::House, &t1, 1) && !ledger.Note(&a, Owner::None, &t1, 1));
    CHECK(OwnerName(Owner::Workshop) == "vehicle workshop");

    std::cout << "entity reservation tests passed\n";
    return 0;
}
