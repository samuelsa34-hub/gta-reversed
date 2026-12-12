#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace livingworld {

enum class WorldMissionKind : std::uint8_t {
    EscortContract, BusinessDelivery, GangMeeting, FictionalHeist
};
enum class WorldMissionState : std::uint8_t {
    Unconfigured, Staged, Active, Completed, Failed, Aborted
};

class MissionDirector final {
public:
    static constexpr std::size_t MaxObjectives = 12;
    static constexpr std::uint32_t MaxDurationMs = 60u * 60u * 1000u;
    static constexpr std::uint32_t MaxReward = 250'000u;

    bool Configure(WorldMissionKind kind, std::vector<std::string> objectives,
                   std::uint32_t durationMs, std::uint32_t gameReward) {
        if (kind > WorldMissionKind::FictionalHeist || objectives.empty() ||
            objectives.size() > MaxObjectives || durationMs == 0 ||
            durationMs > MaxDurationMs || gameReward > MaxReward ||
            m_State == WorldMissionState::Active) return false;
        for (const auto& objective : objectives) {
            if (!ValidName(objective)) return false;
        }
        m_Kind = kind;
        m_Objectives = std::move(objectives);
        m_CurrentObjective = 0;
        m_DurationMs = durationMs;
        m_Reward = gameReward;
        m_State = WorldMissionState::Staged;
        return true;
    }

    bool Start(std::uint32_t nowMs) noexcept {
        if (m_State != WorldMissionState::Staged) return false;
        m_StartedMs = nowMs;
        m_State = WorldMissionState::Active;
        return true;
    }

    bool FinishCurrentObjective() noexcept {
        if (m_State != WorldMissionState::Active ||
            m_CurrentObjective >= m_Objectives.size()) return false;
        ++m_CurrentObjective;
        if (m_CurrentObjective == m_Objectives.size()) {
            m_State = WorldMissionState::Completed;
        }
        return true;
    }

    void Tick(std::uint32_t nowMs) noexcept {
        if (m_State == WorldMissionState::Active &&
            static_cast<std::uint32_t>(nowMs - m_StartedMs) >= m_DurationMs) {
            m_State = WorldMissionState::Failed;
        }
    }

    bool Abort() noexcept {
        if (m_State != WorldMissionState::Active &&
            m_State != WorldMissionState::Staged) return false;
        m_State = WorldMissionState::Aborted;
        return true;
    }

    WorldMissionState State() const noexcept { return m_State; }
    WorldMissionKind Kind() const noexcept { return m_Kind; }
    std::size_t ObjectiveIndex() const noexcept { return m_CurrentObjective; }
    std::size_t ObjectiveCount() const noexcept { return m_Objectives.size(); }
    const std::vector<std::string>& Objectives() const noexcept { return m_Objectives; }
    std::uint32_t RewardIfCompleted() const noexcept {
        return m_State == WorldMissionState::Completed ? m_Reward : 0u;
    }

private:
    static bool ValidName(const std::string& value) {
        if (value.empty() || value.size() > 80) return false;
        for (const auto c : value) {
            const auto ch = static_cast<unsigned char>(c);
            if (ch < 32 || ch == 127) return false;
        }
        return true;
    }

    WorldMissionKind m_Kind{WorldMissionKind::EscortContract};
    WorldMissionState m_State{WorldMissionState::Unconfigured};
    std::vector<std::string> m_Objectives{};
    std::size_t m_CurrentObjective{};
    std::uint32_t m_StartedMs{};
    std::uint32_t m_DurationMs{};
    std::uint32_t m_Reward{};
};
} // namespace livingworld
