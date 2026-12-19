#pragma once
#include <cstdint>

namespace livingworld {

enum class StaffRoutineAction { Suspended, OffDuty, Break, Walk, Stand };

// GTA clock minutes, including shifts crossing midnight. Long shifts have a
// staggered 30-minute break starting 3 to 3.5 game hours after shift start.
constexpr StaffRoutineAction StaffShiftPhase(unsigned minute, unsigned startHour,
                                            unsigned endHour, std::uint32_t id) noexcept {
    if (minute >= 1440 || startHour >= 24 || endHour >= 24 || startHour == endHour)
        return StaffRoutineAction::OffDuty;
    const auto start = startHour * 60u;
    const auto length = (endHour * 60u + 1440u - start) % 1440u;
    const auto elapsed = (minute + 1440u - start) % 1440u;
    if (elapsed >= length) return StaffRoutineAction::OffDuty;
    const auto breakStart = 180u + (id % 4u) * 10u;
    if (length >= 360u && elapsed >= breakStart && elapsed < breakStart + 30u)
        return StaffRoutineAction::Break;
    return StaffRoutineAction::Stand;
}

constexpr bool StaffPatrolSecond(unsigned minute, std::uint32_t id) noexcept {
    return minute < 1440 && ((minute / 20u + id % 2u) % 2u != 0u);
}

struct StaffRoutineReading {
    bool safe{}, eligible{}, nearby{}, tasksFree{}, atTarget{};
    StaffRoutineAction phase{StaffRoutineAction::OffDuty};
};
constexpr StaffRoutineAction DecideStaffRoutine(StaffRoutineReading r) noexcept {
    if (!r.safe || !r.eligible || !r.nearby || !r.tasksFree) return StaffRoutineAction::Suspended;
    if (r.phase != StaffRoutineAction::Stand) return r.phase;
    return r.atTarget ? StaffRoutineAction::Stand : StaffRoutineAction::Walk;
}

class StaffRoutineClock final {
public:
    static constexpr std::uint32_t IntervalMs = 15'000u;
    static constexpr unsigned MaxRequests = 2;
    void Enable(std::uint32_t now) noexcept { m_Enabled = true; m_Last = now; m_Cursor = 0; }
    void Disable() noexcept { m_Enabled = false; }
    bool Enabled() const noexcept { return m_Enabled; }
    bool Poll(std::uint32_t now) noexcept {
        if (!m_Enabled || now - m_Last < IntervalMs) return false;
        m_Last = now;
        return true;
    }
    unsigned Next(unsigned count) noexcept {
        if (!count) return 0;
        const auto next = m_Cursor % count;
        m_Cursor = (next + 1u) % count;
        return next;
    }
private:
    bool m_Enabled{};
    std::uint32_t m_Last{};
    unsigned m_Cursor{};
};

} // namespace livingworld
