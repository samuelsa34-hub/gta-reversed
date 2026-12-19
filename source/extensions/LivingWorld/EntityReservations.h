#pragma once

// Central reservation of peds, vehicles and objects used by Living World
// (audit §5). An entity has at most one Living World owner at a time; another
// module must not take it until the owner releases it. Every slot holds a
// registered reference, so an entity destroyed by the game frees its slot.
//
// The task ledger remembers the primary tasks Living World issued. When an
// original mission starts, only a task that is still exactly the one Living
// World issued (same pointer, same type, still in the ped's primary slot) is
// aborted; native tasks are never touched.
//
// Pure templates: the engine instantiates them with CEntity references
// (EntityReservationsGame.h); tests use a stub reference policy.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace livingworld::reservation {

enum class Owner : std::uint8_t { None, Convoy, Chauffeur, Garage, Workshop, Guests, House, Director };

constexpr std::string_view OwnerName(Owner o) noexcept {
    switch (o) {
    case Owner::None: return "none";
    case Owner::Convoy: return "convoy";
    case Owner::Chauffeur: return "chauffeur";
    case Owner::Garage: return "garage";
    case Owner::Workshop: return "vehicle workshop";
    case Owner::Guests: return "house guests";
    case Owner::House: return "house";
    case Owner::Director: return "director";
    }
    return "?";
}

enum class Result : std::uint8_t { Reserved, AlreadyOwned, Busy, Full, Invalid };

constexpr bool Granted(Result r) noexcept { return r == Result::Reserved || r == Result::AlreadyOwned; }

//! Refs must provide: template<class T> static void Register(T*&); static void CleanUp(T*&).
template <class Entity, class Refs, std::size_t N = 128>
class ReservationTable {
public:
    ReservationTable() = default;
    ReservationTable(const ReservationTable&) = delete;
    ReservationTable& operator=(const ReservationTable&) = delete;

    Result Reserve(Entity* entity, Owner owner) {
        if (!entity || owner == Owner::None) return Result::Invalid;
        Slot* free = nullptr;
        for (auto& s : m_Slots) {
            if (s.entity == entity) return s.owner == owner ? Result::AlreadyOwned : Result::Busy;
            if (!s.entity && !free) free = &s;
        }
        if (!free) return Result::Full;
        free->entity = entity;
        free->owner = owner;
        Refs::Register(free->entity);
        return Result::Reserved;
    }

    bool Release(Entity* entity, Owner owner) {
        if (!entity) return false;
        for (auto& s : m_Slots) {
            if (s.entity == entity && s.owner == owner) {
                Clear(s);
                return true;
            }
        }
        return false;
    }

    std::size_t ReleaseAll(Owner owner) {
        std::size_t n = 0;
        for (auto& s : m_Slots) if (s.entity && s.owner == owner) { Clear(s); ++n; }
        return n;
    }

    void ClearAll() {
        for (auto& s : m_Slots) if (s.entity) Clear(s);
    }

    Owner OwnerOf(const Entity* entity) const noexcept {
        if (!entity) return Owner::None;
        for (const auto& s : m_Slots) if (s.entity == entity) return s.owner;
        return Owner::None;
    }

    bool Allowed(const Entity* entity, Owner owner) const noexcept {
        const auto current = OwnerOf(entity);
        return current == Owner::None || current == owner;
    }

    std::size_t Count(Owner owner) const noexcept {
        std::size_t n = 0;
        for (const auto& s : m_Slots) if (s.entity && s.owner == owner) ++n;
        return n;
    }

    std::size_t Count() const noexcept {
        std::size_t n = 0;
        for (const auto& s : m_Slots) if (s.entity) ++n;
        return n;
    }

private:
    struct Slot {
        Entity* entity{};
        Owner owner{Owner::None};
    };
    static void Clear(Slot& s) {
        Refs::CleanUp(s.entity);
        s.entity = nullptr;
        s.owner = Owner::None;
    }
    std::array<Slot, N> m_Slots{};
};

template <class Ped, class Task, class Refs, std::size_t N = 64>
class TaskLedger {
public:
    TaskLedger() = default;
    TaskLedger(const TaskLedger&) = delete;
    TaskLedger& operator=(const TaskLedger&) = delete;

    //! Remember a primary task Living World just gave to ped. Replaces an older record for the same ped.
    bool Note(Ped* ped, Owner owner, const Task* task, int taskType) {
        if (!ped || !task || owner == Owner::None) return false;
        Slot* target = nullptr;
        for (auto& s : m_Slots) {
            if (s.ped == ped) { target = &s; break; }
            if (!s.ped && !target) target = &s;
        }
        if (!target) return false;
        if (!target->ped) {
            target->ped = ped;
            Refs::Register(target->ped);
        }
        target->owner = owner;
        target->task = task;
        target->taskType = taskType;
        return true;
    }

    //! Abort(ped, task, type) must check that the ped's current primary task is still this
    //! exact task before aborting it, and return whether it aborted. Every record is cleared.
    template <class Abort>
    std::size_t CancelAll(Abort&& abort) {
        std::size_t n = 0;
        for (auto& s : m_Slots) {
            if (s.ped && abort(s.ped, s.task, s.taskType)) ++n;
            Clear(s);
        }
        return n;
    }

    void Forget(Owner owner) {
        for (auto& s : m_Slots) if (s.ped && s.owner == owner) Clear(s);
    }

    void ClearAll() {
        for (auto& s : m_Slots) if (s.ped) Clear(s);
    }

    std::size_t Count() const noexcept {
        std::size_t n = 0;
        for (const auto& s : m_Slots) if (s.ped) ++n;
        return n;
    }

private:
    struct Slot {
        Ped* ped{};
        Owner owner{Owner::None};
        const Task* task{};
        int taskType{};
    };
    static void Clear(Slot& s) {
        if (s.ped) Refs::CleanUp(s.ped);
        s = Slot{};
    }
    std::array<Slot, N> m_Slots{};
};

} // namespace livingworld::reservation
