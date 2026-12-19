#pragma once

// Lightweight access to the central reservation table (EntityReservations.h) for
// Living World code that is also compiled in the portable tests. The engine
// installs the hooks (EntityReservations.cpp); without hooks everything is allowed,
// which is the reference behaviour of the portable tests unless they install fakes.

#include "EntityReservations.h"

class CVehicle;
class CPed;

namespace livingworld::reservation {

enum class Op : std::uint8_t { Reserve, Release, Query };

struct Hooks {
    bool (*vehicle)(CVehicle*, Owner, Op){};
    bool (*ped)(CPed*, Owner, Op){};
    void (*noteTask)(CPed*, Owner){};
};

inline Hooks& ActiveHooks() noexcept {
    static Hooks hooks{};
    return hooks;
}

inline bool TryReserve(CVehicle* v, Owner o) { auto f = ActiveHooks().vehicle; return !f || f(v, o, Op::Reserve); }
inline void Release(CVehicle* v, Owner o) { if (auto f = ActiveHooks().vehicle) f(v, o, Op::Release); }
inline bool Allowed(CVehicle* v, Owner o) { auto f = ActiveHooks().vehicle; return !f || f(v, o, Op::Query); }

inline bool TryReserve(CPed* p, Owner o) { auto f = ActiveHooks().ped; return !f || f(p, o, Op::Reserve); }
inline void Release(CPed* p, Owner o) { if (auto f = ActiveHooks().ped) f(p, o, Op::Release); }
inline bool Allowed(CPed* p, Owner o) { auto f = ActiveHooks().ped; return !f || f(p, o, Op::Query); }

//! Call right after giving ped a primary task: Living World is responsible for it.
inline void NoteTask(CPed* p, Owner o) { if (auto f = ActiveHooks().noteTask) f(p, o); }

} // namespace livingworld::reservation
