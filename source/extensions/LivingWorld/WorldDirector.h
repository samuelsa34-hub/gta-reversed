#pragma once

#include "PoliceEvidence.h"
#include "SpecialAgencyWorld.h"
#include "MissionDirector.h"
#include "SocialRelations.h"
#include "EstateEconomy.h"
#include <cstdint>

namespace livingworld {

// Deterministic foundation to connect future GTA game hooks. No native game
// entities are owned here: these are independent simulated systems only.
class WorldDirector final {
public:
    SpecialAgencyWorld& Agencies() noexcept { return m_Agencies; }
    const SpecialAgencyWorld& Agencies() const noexcept { return m_Agencies; }
    PoliceEvidenceLedger& Police() noexcept { return m_Police; }
    MissionDirector& Missions() noexcept { return m_Missions; }
    SocialRelations& Social() noexcept { return m_Social; }
    EstateEconomy& Economy() noexcept { return m_Economy; }

    const PoliceEvidenceLedger& Police() const noexcept { return m_Police; }
    const MissionDirector& Missions() const noexcept { return m_Missions; }
    const SocialRelations& Social() const noexcept { return m_Social; }
    const EstateEconomy& Economy() const noexcept { return m_Economy; }

    void Tick(std::uint32_t timeMs) {
        m_Police.Expire(timeMs);
        m_Missions.Tick(timeMs);
    }
private:
    SpecialAgencyWorld m_Agencies{};
    PoliceEvidenceLedger m_Police{};
    MissionDirector m_Missions{};
    SocialRelations m_Social{};
    EstateEconomy m_Economy{};
};
} // namespace livingworld
