#pragma once

#include "SocialRelations.h"
#include <cstdint>

namespace livingworld {

// A fictional lieutenant must have enough trust AND a scheduled meeting
// invitation before offering a simulated GPS mission. Not a real GTA NPC.
inline bool CanOfferLieutenantContract(const SocialRelations& social,
                                       std::uint32_t contactId) noexcept {
    for (const auto& contact : social.Contacts()) {
        if (contact.id != contactId) continue;
        return contact.role == SocialRole::Lieutenant && contact.trust >= 60
            && contact.invitation.has_value()
            && *contact.invitation == SocialInvitation::Meeting;
    }
    return false;
}

constexpr std::uint32_t WantedEvidenceCooldownMs = 20'000u;

// Read-only observation of the GTA wanted level. Never edits the police,
// and never replays a report after a mission or enabling the observer.
constexpr bool ShouldReportWantedRise(bool baselineReady, bool enabled,
                                       bool scriptedMission, bool playerAlive,
                                       unsigned previousWanted, unsigned currentWanted,
                                       std::uint32_t nowMs, std::uint32_t lastReportMs,
                                       bool hasPreviousReport) noexcept {
    return baselineReady && enabled && !scriptedMission && playerAlive
        && currentWanted <= 6 && currentWanted > previousWanted
        && (!hasPreviousReport ||
            static_cast<std::uint32_t>(nowMs - lastReportMs) >= WantedEvidenceCooldownMs);
}

constexpr unsigned WantedReportConfidence(unsigned wanted) noexcept {
    return wanted >= 6 ? 92u : (50u + wanted * 7u);
}

} // namespace livingworld
