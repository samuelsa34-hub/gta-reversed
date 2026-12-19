#pragma once
#include <cstdint>

namespace livingworld {

inline constexpr std::uint32_t HqWorkMs = 90'000u;
inline constexpr std::uint32_t HqBreakMs = 30'000u;
inline constexpr std::uint32_t HqPollMs = 30'000u;

enum class HqRoutineAction { Suspended, Break, WalkToOffice, WorkAtOffice };

// Stagger breaks by contact ID, using unsigned elapsed time across timer wrap.
constexpr bool HqOnBreak(std::uint32_t now, std::uint32_t started,
                         std::uint32_t contactId) noexcept {
    constexpr auto cycle = HqWorkMs + HqBreakMs;
    const auto offset = (contactId % 4u) * HqBreakMs;
    return ((now - started) % cycle + offset) % cycle >= HqWorkMs;
}

class HqRoutineClock final {
public:
    void Enable(std::uint32_t now) noexcept {
        m_Enabled = true; m_Started = now; m_LastPoll = now;
    }
    void Disable() noexcept { m_Enabled = false; }
    bool Enabled() const noexcept { return m_Enabled; }
    std::uint32_t Started() const noexcept { return m_Started; }
    bool Poll(std::uint32_t now) noexcept {
        if (!m_Enabled || now - m_LastPoll < HqPollMs) return false;
        m_LastPoll = now; // Never replay missed polls.
        return true;
    }
private:
    bool m_Enabled{};
    std::uint32_t m_Started{}, m_LastPoll{};
};

struct HqRoutineReading {
    bool safeContext{}; // Alive, on foot, off missions, no wanted level.
    bool assignedFollower{};
    bool localReachable{}; // Same area/floor, near CJ and target.
    bool tasksFree{}; // Do not overwrite occupied primary/event/attack slots.
    bool onBreak{};
    bool atOffice{};
};

constexpr HqRoutineAction DecideHqRoutine(HqRoutineReading r) noexcept {
    if (!r.safeContext || !r.assignedFollower || !r.localReachable || !r.tasksFree)
        return HqRoutineAction::Suspended;
    if (r.onBreak) return HqRoutineAction::Break;
    return r.atOffice ? HqRoutineAction::WorkAtOffice : HqRoutineAction::WalkToOffice;
}

} // namespace livingworld
