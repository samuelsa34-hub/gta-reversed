#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace livingworld {

enum class HqMeetingState { Idle, Gathering, Briefing, Completed, Cancelled, TimedOut };

class HqMeetingSession final {
public:
    static constexpr std::size_t Capacity = 7;
    static constexpr std::uint32_t DeadlineMs = 120'000u;
    static constexpr std::uint32_t BriefingMs = 10'000u;
    using Participants = std::array<std::uint32_t, Capacity>;

    bool Active() const noexcept {
        return m_State == HqMeetingState::Gathering || m_State == HqMeetingState::Briefing;
    }
    HqMeetingState State() const noexcept { return m_State; }
    const Participants& Members() const noexcept { return m_Members; }
    std::size_t Count() const noexcept { return m_Count; }
    std::size_t Present() const noexcept { return m_Present; }
    bool Start(const Participants& members, std::uint32_t now) noexcept {
        if (Active()) return false;
        std::size_t count = 0;
        for (std::size_t i = 0; i < members.size(); ++i) {
            if (!members[i]) continue;
            ++count;
            for (std::size_t j = 0; j < i; ++j)
                if (members[i] == members[j]) return false;
        }
        if (count < 2) return false;
        m_Members = members;
        m_Count = count;
        m_Present = 0;
        m_Start = now;
        m_BriefStart = 0;
        m_CjPresent = false;
        m_State = HqMeetingState::Gathering;
        return true;
    }
    void Observe(std::uint32_t now, bool safe, bool allLinked, bool cjPresent,
                 const std::array<bool, Capacity>& present) noexcept {
        if (!Active()) return;
        m_Present = 0;
        for (std::size_t i = 0; i < m_Members.size(); ++i)
            if (m_Members[i] && present[i]) ++m_Present;
        m_CjPresent = cjPresent;
        if (!safe || !allLinked) { Cancel(); return; }
        if (now - m_Start >= DeadlineMs) { m_State = HqMeetingState::TimedOut; return; }
        if (m_State == HqMeetingState::Briefing && !Ready()) Cancel();
    }
    bool Ready() const noexcept { return Active() && m_CjPresent && m_Present == m_Count; }
    bool BeginBriefing(std::uint32_t now) noexcept {
        if (m_State != HqMeetingState::Gathering || !Ready() || now - m_Start >= DeadlineMs)
            return false;
        m_BriefStart = now;
        m_State = HqMeetingState::Briefing;
        return true;
    }
    bool Finish(std::uint32_t now) noexcept {
        if (m_State != HqMeetingState::Briefing || !Ready() ||
            now - m_BriefStart < BriefingMs || now - m_Start >= DeadlineMs) return false;
        m_State = HqMeetingState::Completed;
        return true;
    }
    bool Cancel() noexcept {
        if (!Active()) return false;
        m_State = HqMeetingState::Cancelled;
        return true;
    }
private:
    HqMeetingState m_State{HqMeetingState::Idle};
    Participants m_Members{};
    std::size_t m_Count{}, m_Present{};
    std::uint32_t m_Start{}, m_BriefStart{};
    bool m_CjPresent{};
};

} // namespace livingworld
