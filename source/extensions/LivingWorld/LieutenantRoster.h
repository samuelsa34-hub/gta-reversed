#pragma once
#include "MissionDirector.h"
#include "FreeRoamContractPolicy.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace livingworld {

// Addresses of actor slots must never change while GTA holds references to them.
template<class Actor, std::size_t Capacity = 7>
class LieutenantRoster final {
public:
    struct Entry {
        std::uint32_t contactId{};
        Actor* actor{};
        MissionDirector mission{};
        FreeRoamPoint target{};
    };
    LieutenantRoster() = default;
    LieutenantRoster(const LieutenantRoster&) = delete;
    LieutenantRoster& operator=(const LieutenantRoster&) = delete;
    LieutenantRoster(LieutenantRoster&&) = delete;
    LieutenantRoster& operator=(LieutenantRoster&&) = delete;

    const auto& Entries() const noexcept { return m_Entries; }
    auto& Entries() noexcept { return m_Entries; }
    Entry* Find(std::uint32_t id) noexcept {
        if (id) for (auto& e : m_Entries) if (e.contactId == id) return &e;
        return nullptr;
    }
    const Entry* Find(std::uint32_t id) const noexcept {
        if (id) for (const auto& e : m_Entries) if (e.contactId == id) return &e;
        return nullptr;
    }
    bool IsAssigned(const Actor* actor) const noexcept {
        if (!actor) return false;
        for (const auto& e : m_Entries) if (e.actor == actor) return true;
        return false;
    }
    template<class Register>
    bool Bind(std::uint32_t id, Actor* actor, Register registerRef) {
        if (!id || !actor || Find(id) || IsAssigned(actor)) return false;
        for (auto& e : m_Entries) {
            if (e.contactId) continue;
            e.contactId = id;
            e.actor = actor;
            registerRef(e.actor);
            if (!e.actor) { e.contactId = 0; return false; }
            return true;
        }
        return false;
    }
    template<class Release>
    bool Clear(std::uint32_t id, Release releaseRef) {
        auto* e = Find(id);
        if (!e) return false;
        if (e->actor) releaseRef(e->actor);
        *e = Entry{};
        return true;
    }
    template<class Release>
    void ClearAll(Release releaseRef) {
        for (auto& e : m_Entries) if (e.contactId) Clear(e.contactId, releaseRef);
    }

private:
    std::array<Entry, Capacity> m_Entries{};
};

// Two active arrival circles may not intersect (XY matches the native GPS policy).
inline bool LieutenantTargetsOverlap(FreeRoamPoint a, FreeRoamPoint b) noexcept {
    if (!ValidFreeRoamPoint(a) || !ValidFreeRoamPoint(b)) return true;
    const float dx = a.x - b.x, dy = a.y - b.y;
    const float diameter = 2.0f * FreeRoamArrivalRadiusMeters;
    return dx * dx + dy * dy <= diameter * diameter;
}

} // namespace livingworld
