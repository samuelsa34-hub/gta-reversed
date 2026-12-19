#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace livingworld {

// Fictional GTA-only evidence. Never captures real people or external data.
enum class EvidenceKind : std::uint8_t { Witness, VehiclePlate, Appearance, Clothing, Location };

struct PoliceEvidence {
    std::uint32_t id{};
    EvidenceKind kind{EvidenceKind::Witness};
    std::uint8_t confidence{};
    std::uint32_t reportedMs{};
};

class PoliceEvidenceLedger final {
public:
    static constexpr std::size_t MaxEvidence = 24;
    static constexpr std::uint32_t ExpireAfterMs = 10u * 60u * 1000u;

    const std::vector<PoliceEvidence>& Records() const noexcept { return m_Records; }

    std::optional<std::uint32_t> Record(EvidenceKind kind, unsigned confidence,
                                         std::uint32_t nowMs) {
        if (kind > EvidenceKind::Location || confidence == 0 || confidence > 100 ||
            m_Records.size() >= MaxEvidence || m_NextId > 1'000'000) return std::nullopt;
        const auto id = m_NextId++;
        m_Records.push_back({id, kind, static_cast<std::uint8_t>(confidence), nowMs});
        return id;
    }

    bool Dismiss(std::uint32_t id) {
        const auto it = std::find_if(m_Records.begin(), m_Records.end(),
            [id](const PoliceEvidence& e) { return e.id == id; });
        if (it == m_Records.end()) return false;
        m_Records.erase(it);
        return true;
    }

    void Expire(std::uint32_t nowMs) {
        std::erase_if(m_Records, [nowMs](const PoliceEvidence& e) {
            return static_cast<std::uint32_t>(nowMs - e.reportedMs) >= ExpireAfterMs;
        });
    }

    unsigned Suspicion(std::uint32_t nowMs) const noexcept {
        unsigned score = 0;
        for (const auto& e : m_Records) {
            const auto age = static_cast<std::uint32_t>(nowMs - e.reportedMs);
            if (age >= ExpireAfterMs) continue;
            // Confident corroboration matters; old reports weaken over time.
            const unsigned weight = age < ExpireAfterMs / 2 ? 100u : 50u;
            score += static_cast<unsigned>(e.confidence) * weight / 100u;
        }
        return score;
    }

    unsigned SimulatedHeat(std::uint32_t nowMs) const noexcept {
        const auto score = Suspicion(nowMs);
        if (score >= 450) return 5;
        if (score >= 300) return 4;
        if (score >= 200) return 3;
        if (score >= 110) return 2;
        if (score >= 40) return 1;
        return 0;
    }

private:
    std::vector<PoliceEvidence> m_Records{};
    std::uint32_t m_NextId{1};
};
} // namespace livingworld
