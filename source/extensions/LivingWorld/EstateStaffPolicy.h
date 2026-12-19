#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace livingworld {

enum class StaffRole : std::uint8_t {
    Chauffeur, Bodyguard, SecurityChief, GarageManager, Maintenance, Cook, EstateManager, Assistant
};
enum class StaffStatus { OffDuty, Unlinked, Unavailable, AwayFromPost, AtPost };
struct StaffPoint { float x{}, y{}, z{}; int area{-1}; };

inline bool StaffNear(StaffPoint a, StaffPoint b, float radius, float height) noexcept {
    if (a.area < 0 || a.area != b.area || !std::isfinite(a.x) || !std::isfinite(a.y) ||
        !std::isfinite(a.z) || !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z)) return false;
    const float dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy <= radius * radius && std::fabs(a.z - b.z) <= height;
}
constexpr bool StaffOnDuty(unsigned hour, unsigned start, unsigned end) noexcept {
    if (hour >= 24 || start >= 24 || end >= 24 || start == end) return false;
    return start < end ? hour >= start && hour < end : hour >= start || hour < end;
}

template<class Actor, std::size_t Capacity = 32>
class EstateStaffRoster final {
public:
    struct Entry {
        std::uint32_t contactId{};
        StaffRole role{};
        unsigned start{}, end{};
        StaffPoint post{};
        Actor* actor{};
        StaffPoint patrol{};
        std::uint64_t salary{200};
    };
    static constexpr std::uint64_t MaxSalary = 10'000;
    EstateStaffRoster() = default;
    EstateStaffRoster(const EstateStaffRoster&) = delete;
    EstateStaffRoster& operator=(const EstateStaffRoster&) = delete;
    const auto& Entries() const noexcept { return m_Entries; }
    const Entry* Find(std::uint32_t id) const noexcept {
        if (id) for (const auto& e : m_Entries) if (e.contactId == id) return &e;
        return nullptr;
    }
    bool HasActor(const Actor* actor) const noexcept {
        if (!actor) return false;
        for (const auto& e : m_Entries) if (e.actor == actor) return true;
        return false;
    }
    bool Assign(std::uint32_t id, StaffRole role, unsigned start, unsigned end,
                StaffPoint post, StaffPoint center) noexcept {
        if (!id || role > StaffRole::Assistant || start >= 24 || end >= 24 || start == end ||
            !StaffNear(post, center, 120.f, 25.f)) return false;
        Entry* slot = nullptr;
        for (auto& e : m_Entries) {
            if (e.contactId == id) { slot = &e; break; }
            if (!e.contactId && !slot) slot = &e;
        }
        if (!slot) return false;
        *slot = {id, role, start, end, post, slot->actor, {}, slot->salary};
        return true;
    }
    bool SetSalary(std::uint32_t id, std::uint64_t salary) noexcept {
        if (!id || salary > MaxSalary) return false;
        for (auto& e : m_Entries) if (e.contactId == id) { e.salary = salary; return true; }
        return false;
    }
    std::uint64_t Payroll() const noexcept {
        std::uint64_t total = 0;
        for (const auto& e : m_Entries) if (e.contactId) total += e.salary;
        return total;
    }
    bool SetPatrol(std::uint32_t id, StaffPoint point, StaffPoint center) noexcept {
        if (id) for (auto& e : m_Entries) if (e.contactId == id) {
            if ((e.role != StaffRole::Bodyguard && e.role != StaffRole::SecurityChief) ||
                !StaffNear(point, center, 120.f, 25.f) || !StaffNear(point, e.post, 15.f, 1.5f) ||
                StaffNear(point, e.post, 5.f, 1.5f)) return false;
            e.patrol = point;
            return true;
        }
        return false;
    }
    template<class Register>
    bool Bind(std::uint32_t id, Actor* actor, Register reg) {
        if (!actor || HasActor(actor)) return false;
        if (id) for (auto& e : m_Entries) if (e.contactId == id && !e.actor) {
            e.actor = actor;
            reg(e.actor);
            return e.actor != nullptr;
        }
        return false;
    }
    template<class Release>
    bool Unbind(std::uint32_t id, Release release) {
        if (id) for (auto& e : m_Entries) if (e.contactId == id && e.actor) {
            release(e.actor); e.actor = nullptr; return true;
        }
        return false;
    }
    template<class Release>
    bool Remove(std::uint32_t id, Release release) {
        if (id) for (auto& e : m_Entries) if (e.contactId == id) {
            if (e.actor) release(e.actor);
            e = {}; return true;
        }
        return false;
    }
    template<class Release>
    void Clear(Release release) {
        for (auto& e : m_Entries) if (e.contactId) Remove(e.contactId, release);
    }
    // Source must contain value-only records; destination reference slots
    // are cleaned before copying, and remain at their original addresses.
    template<class Release>
    bool ReplaceUnlinked(const EstateStaffRoster& source, Release release) {
        if (&source == this) return false;
        for (const auto& e : source.m_Entries) if (e.actor) return false;
        Clear(release);
        m_Entries = source.m_Entries;
        return true;
    }
    static StaffStatus Status(const Entry& e, unsigned hour, bool available, StaffPoint actual) noexcept {
        if (!StaffOnDuty(hour, e.start, e.end)) return StaffStatus::OffDuty;
        if (!e.actor) return StaffStatus::Unlinked;
        if (!available) return StaffStatus::Unavailable;
        return StaffNear(actual, e.post, 3.f, 1.5f) ? StaffStatus::AtPost : StaffStatus::AwayFromPost;
    }
private:
    std::array<Entry, Capacity> m_Entries{};
};

} // namespace livingworld
