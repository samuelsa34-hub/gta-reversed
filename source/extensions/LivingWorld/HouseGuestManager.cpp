#include "StdInc.h"
#include "HouseGuestManager.h"
#include "HomeGuestPolicy.h"
#include "HouseSocialRuntime.h"
#include "PlayerPed.h"
#include "Entity.h"

#include <array>
#include <cmath>

namespace livingworld {
namespace {

float DistToHomeSq(const CPed* ped, const HouseActivityPolicy& home) {
    const auto p = ped->GetPosition();
    const auto c = home.Home();
    const float dx = p.x - c[0], dy = p.y - c[1];
    return dx * dx + dy * dy;
}

bool PlayerNearHome(CPlayerPed* player, const HouseActivityPolicy& home) {
    if (!player || !home.HasHome() || player->bInVehicle) return false;
    const auto p = player->GetPosition();
    return std::fabs(p.z - home.Home()[2]) <= 12.f && DistToHomeSq(player, home) <= sq(40.f);
}
}

HouseGuestManager::~HouseGuestManager() {
    // At shutdown do not touch player group pointers; return borrowed NPCs
    // to their original ordinary pedestrian classification.
    Release(nullptr, HouseActivityPolicy{}, false);
}

std::size_t HouseGuestManager::Count() const noexcept {
    std::size_t total = 0;
    for (const auto* guest : m_Guests) if (guest) ++total;
    return total;
}

std::size_t HouseGuestManager::Start(CPlayerPed* player, const HouseActivityPolicy& home,
                                    std::uint32_t now) {
    if (m_Active || !player || !player->IsAlive() || !home.HasHome()
        || home.Spots().empty() || !PlayerNearHome(player, home)
        || CTheScripts::IsPlayerOnAMission()) return 0;

    auto& membership = player->GetPlayerGroup().GetMembership();
    // Snapshot the view before removing followers: removing during range
    // iteration can invalidate the filter iterator's current element.
    std::array<CPed*, 7> candidates{};
    std::size_t n = 0;
    for (auto* guest : membership.GetFollowers()) {
        if (n < candidates.size()) candidates[n++] = guest;
    }
    m_HomeArea = static_cast<int>(player->GetAreaCode());
    for (std::size_t i = 0; i < n && m_Allocated < MaxGuests; ++i) {
        auto* const guest = candidates[i];
        if (!guest) continue;
        const GuestEligibility e{
            .recruited = membership.IsFollower(guest),
            .alive = guest->IsAlive(),
            .onFoot = !guest->bInVehicle,
            .ordinaryPed = guest->IsCreatedBy(PED_GAME),
            .sameArea = guest->GetAreaCode() == player->GetAreaCode(),
            .missionActive = false,
            .homeDistanceSquared = DistToHomeSq(guest, home)
        };
        if (!CanHostGuest(e) ||
            std::fabs(guest->GetPosition().z - home.Home()[2]) > 12.f) continue;

        // Only detach a member after GTA accepted the first normal task.
        const auto& spot = home.Spots()[m_Allocated % home.Spots().size()];
        if (!RequestGangHouseActivity(guest, player, spot)) continue;

        // A temporary mission-protected classification avoids immediate
        // deletion by GTA's ambient population cleanup. Restore it on exit.
        guest->SetCreatedBy(PED_GAME_MISSION);
        m_Guests[m_Allocated] = guest;
        CEntity::SafeRegisterRef(m_Guests[m_Allocated]);
        ++m_Allocated;
        membership.RemoveMember(guest); // No longer forced to follow CJ.
    }
    m_Active = m_Allocated != 0;
    m_StartedAt = now;
    return Count();
}

std::size_t HouseGuestManager::Dispatch(const HouseActivityPolicy& home) {
    if (!m_Active || home.Spots().empty() || CTheScripts::IsPlayerOnAMission()) return 0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < m_Allocated; ++i) {
        if (m_Guests[i] && RequestHomeGuestActivity(
            m_Guests[i], home.Spots()[i % home.Spots().size()], m_HomeArea)) {
            ++count;
        }
    }
    return count;
}

void HouseGuestManager::Update(CPlayerPed* player, const HouseActivityPolicy& home,
                               std::uint32_t now) {
    if (!m_Active) return;
    if (!player || !player->IsAlive() || CTheScripts::IsPlayerOnAMission()
        || GuestSessionExpired(now, m_StartedAt)) {
        Release(player, home, true);
    }
}

void HouseGuestManager::Release(CPlayerPed* player, const HouseActivityPolicy& home,
                                bool tryRejoin) {
    auto* membership = player ? &player->GetPlayerGroup().GetMembership() : nullptr;
    for (auto& guest : m_Guests) {
        if (!guest) continue;
        // Restore only the ownership we changed; never override a later game
        // conversion to a different mission/script ownership type.
        if (guest->IsCreatedBy(PED_GAME_MISSION)) {
            guest->SetCreatedBy(PED_GAME);
        }
        if (tryRejoin && membership && !CTheScripts::IsPlayerOnAMission()
            && guest->IsAlive() && !guest->bInVehicle
            && PlayerNearHome(player, home)
            && guest->GetAreaCode() == player->GetAreaCode()
            && membership->CanAddFollower() && !membership->IsFollower(guest)) {
            membership->AddFollower(guest);
        }
        CEntity::SafeCleanUpRef(guest);
        guest = nullptr;
    }
    m_Allocated = 0;
    m_Active = false;
    m_StartedAt = 0;
}

} // namespace livingworld
