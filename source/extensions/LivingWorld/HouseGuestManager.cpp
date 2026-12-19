#include "StdInc.h"
#include "HouseGuestManager.h"
#include "HomeGuestPolicy.h"
#include "EstateAssignmentPolicy.h"
#include "HouseSocialRuntime.h"
#include "ReservationHooks.h"
#include "PlayerPed.h"
#include "Entity.h"
#include "Population.h"
#include "Streaming.h"
#include "Pools/Pools.h"
#include "Pools/PedPool.h"
#include "Enums/ePedModel.h"

#include <array>
#include <cmath>
#include <algorithm>

namespace livingworld {
namespace {
constexpr std::array<eModelID, 6> kGuestModels{
    MODEL_BFYRI, MODEL_BMYRI, MODEL_WFYRI,
    MODEL_WMYRI, MODEL_BFYST, MODEL_BMYDJ
};

bool RegisterGuestReference(CPed*& slot, CPed* guest) {
    if (!guest || slot) return false;
    slot = guest;
    CEntity::SafeRegisterRef(slot);
    const auto address = reinterpret_cast<CEntity**>(&slot);
    for (auto* ref = guest->m_pReferences; ref; ref = ref->m_pNext)
        if (ref->m_ppEntity == address) return true;
    slot = nullptr;
    return false;
}

float DistToHomeSq(const CPed* ped, const HouseActivityPolicy& home) {
    const auto p = ped->GetPosition();
    const auto c = home.Home();
    const float dx = p.x - c[0], dy = p.y - c[1];
    return dx * dx + dy * dy;
}

bool PlayerNearHome(CPlayerPed* player, const HouseActivityPolicy& home) {
    if (!player || !home.HasHome() || player->bInVehicle) return false;
    const auto p = player->GetPosition();
    return std::fabs(p.z - home.Home()[2]) <= 25.f && DistToHomeSq(player, home) <= sq(120.f);
}
}

HouseGuestManager::~HouseGuestManager() {
    // At shutdown release only civilian ownership; never mutate CJ's group.
    Release(nullptr, HouseActivityPolicy{}, false);
}

std::size_t HouseGuestManager::Count() const noexcept {
    std::size_t total = 0;
    for (const auto* guest : m_Guests) if (guest) ++total;
    return total;
}

std::size_t HouseGuestManager::GangCount() const noexcept {
    std::size_t total = 0;
    for (std::size_t i = 0; i < m_Allocated; ++i) {
        if (m_Guests[i] && m_FormerFollower[i]) ++total;
    }
    return total;
}

std::size_t HouseGuestManager::VisitorCount() const noexcept {
    return Count() - GangCount();
}

std::size_t HouseGuestManager::Start(CPlayerPed* player, const HouseActivityPolicy& home,
                                    std::uint32_t now) {
    if (!player || !player->IsAlive() || player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN || !home.HasHome()
        || home.Spots().empty() || !PlayerNearHome(player, home)
        || CTheScripts::IsPlayerOnAMission() || m_Allocated >= MaxGuests
        || (m_Active && (GuestSessionExpired(now, m_StartedAt) ||
                         m_HomeArea != static_cast<int>(player->GetAreaCode())))) return 0;
    const bool wasActive = m_Active;

    auto& membership = player->GetPlayerGroup().GetMembership();
    // Snapshot the current group; never detach recruited followers.
    std::array<CPed*, 7> candidates{};
    std::size_t n = 0;
    for (auto* guest : membership.GetFollowers()) {
        if (n < candidates.size()) candidates[n++] = guest;
    }
    m_HomeArea = static_cast<int>(player->GetAreaCode());
    for (std::size_t i = 0; i < n && m_Allocated < MaxGuests; ++i) {
        auto* const guest = candidates[i];
        if (!guest || std::find(m_Guests.begin(), m_Guests.end(), guest) != m_Guests.end()) continue;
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
            std::fabs(guest->GetPosition().z - home.Home()[2]) > 25.f) continue;

        // Keep the native group intact even after GTA accepts the task.
        const auto& spot = home.Spots()[ChooseEstateStationIndex(home.Spots(), true, m_Allocated)];
        auto& slot = m_Guests[m_Allocated];
        if (!reservation::TryReserve(guest, m_Owner)) continue; // driven by another Living World module
        if (!RegisterGuestReference(slot, guest)) {
            reservation::Release(guest, m_Owner);
            continue;
        }
        if (!RequestGangHouseActivity(guest, player, spot, nullptr, m_Owner)) {
            reservation::Release(guest, m_Owner);
            CEntity::SafeCleanUpRef(slot);
            slot = nullptr;
            continue;
        }

        // Recruits remain owned by GTA's group AI, not this guest session.
        m_FormerFollower[m_Allocated] = true;
        ++m_Allocated;
    }
    m_Active = m_Allocated != 0;
    if (!wasActive) m_StartedAt = now;
    return Count();
}

std::size_t HouseGuestManager::PopulateTo(
    CPlayerPed* player, const HouseActivityPolicy& home,
    std::uint32_t now, std::size_t target
) {
    if (!player || !player->IsAlive() || player->bInVehicle || player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN
        || !home.HasHome() || home.Spots().empty()
        || !PlayerNearHome(player, home) || CTheScripts::IsPlayerOnAMission()
        || (m_Active && (GuestSessionExpired(now, m_StartedAt) ||
                         m_HomeArea != static_cast<int>(player->GetAreaCode())))) return 0;
    auto* const pool = GetPedPool();
    if (!pool) return 0;
    const auto needed = GuestsNeeded(m_Allocated, target, home.Spots().size(),
                                    pool->GetNoOfFreeSpaces());
    if (!needed) return 0;

    const auto& models = kGuestModels;
    // LW-007: request only; never block the game on a synchronous load. If nothing is
    // resident yet the request is retried by PumpPending().
    bool anyLoaded = false;
    for (const auto model : models) {
        CStreaming::RequestModel(model, STREAMING_MISSION_REQUIRED);
        anyLoaded = anyLoaded || CStreaming::IsModelLoaded(model);
    }
    if (!anyLoaded) {
        m_Retry.Arm(target, now); // keeps the first deadline (LW-026)
        return 0;
    }
    m_Retry.Clear();
    if (!m_Active) {
        m_StartedAt = now;
        m_HomeArea = static_cast<int>(player->GetAreaCode());
    }

    std::size_t added = 0;
    for (std::size_t attempt = 0; attempt < needed + models.size() && added < needed; ++attempt) {
        const auto model = models[attempt % models.size()];
        if (!CStreaming::IsModelLoaded(model)) continue;
        if (pool->GetNoOfFreeSpaces() <= 16) break;

        const auto slot = m_Allocated;
        const auto& station = home.Spots()[ChooseEstateStationIndex(home.Spots(), false, slot)];
        const auto row = slot / home.Spots().size();
        const float ox = row % 3 == 0 ? 0.f : row % 3 == 1 ? 1.4f : -1.4f;
        const float oy = row % 3 == 0 ? 1.4f : -1.4f;
        const CVector point{station.point[0] + ox, station.point[1] + oy, station.point[2]};
        auto* const guest = CPopulation::AddPed(
            CPopulation::IsFemale(model) ? PED_TYPE_CIVFEMALE : PED_TYPE_CIVMALE,
            model, point, false
        );
        if (!guest) continue;
        guest->SetAreaCode(player->GetAreaCode());
        auto& tracked = m_Guests[slot];
        if (!guest->PositionAnyPedOutOfCollision() || !reservation::TryReserve(guest, m_Owner) ||
            !RegisterGuestReference(tracked, guest)) {
            reservation::Release(guest, m_Owner);
            // Newly created actor has not been handed to any other game system.
            CPopulation::RemovePed(guest);
            continue;
        }
        if (!RequestHomeGuestActivity(guest, station, m_HomeArea, m_Owner)) {
            reservation::Release(guest, m_Owner);
            CEntity::SafeCleanUpRef(tracked);
            tracked = nullptr;
            CPopulation::RemovePed(guest);
            continue;
        }
        // Protect against immediate ambient population cleanup for this
        // bounded session; return to ordinary population ownership on exit.
        guest->SetCreatedBy(PED_GAME_MISSION);
        m_FormerFollower[slot] = false;
        ++m_Allocated;
        ++added;
        m_Active = true;
    }
    for (const auto model : models) CStreaming::SetModelIsDeletable(model);
    if (!m_Active) m_StartedAt = 0;
    return added;
}

void HouseGuestManager::ReleaseRequestedModels() {
    for (const auto model : kGuestModels) CStreaming::SetModelIsDeletable(model);
}

std::size_t HouseGuestManager::PumpPending(CPlayerPed* player, const HouseActivityPolicy& home, std::uint32_t now) {
    if (!m_Retry.armed) return 0;
    if (m_Retry.Expired(now)) {
        ReleaseRequestedModels(); // gave up: drop the mission requirement on the models
        m_Retry.Clear();
        return 0;
    }
    // Stays armed (same deadline) unless the models are resident and the populate ran.
    return PopulateTo(player, home, now, m_Retry.target);
}

std::size_t HouseGuestManager::Dispatch(const HouseActivityPolicy& home) {
    if (!m_Active || home.Spots().empty() || CTheScripts::IsPlayerOnAMission()) return 0;
    std::size_t count = 0;
    auto* player = FindPlayerPed();
    if (!PlayerNearHome(player, home) || !player->IsAlive() ||
        static_cast<int>(player->GetAreaCode()) != m_HomeArea ||
        player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN) return 0;
    for (std::size_t i = 0; i < m_Allocated; ++i) {
        auto* guest = m_Guests[i];
        if (!guest) continue;
        const auto& spot = home.Spots()[ChooseEstateStationIndex(home.Spots(), m_FormerFollower[i], i)];
        if (m_FormerFollower[i]) {
            if (player && PlayerNearHome(player, home) && RequestGangHouseActivity(guest, player, spot, nullptr, m_Owner)) ++count;
        } else if (player && !player->GetPlayerGroup().GetMembership().IsFollower(guest) &&
                   RequestHomeGuestActivity(guest, spot, m_HomeArea, m_Owner)) {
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

void HouseGuestManager::Release(CPlayerPed*, const HouseActivityPolicy&, bool) {
    if (m_Retry.armed) { // cancel a populate still waiting for models
        ReleaseRequestedModels();
        m_Retry.Clear();
    }
    for (auto& guest : m_Guests) {
        if (!guest) continue;
        // Restore only the ownership we changed; never override a later game
        // conversion to a different mission/script ownership type.
        const auto slot = static_cast<std::size_t>(&guest - m_Guests.data());
        if (!m_FormerFollower[slot] && guest->IsCreatedBy(PED_GAME_MISSION)) {
            guest->SetCreatedBy(PED_GAME);
        }
        reservation::Release(guest, m_Owner);
        CEntity::SafeCleanUpRef(guest);
        guest = nullptr;
        m_FormerFollower[slot] = false;
    }
    m_Allocated = 0;
    m_Active = false;
    m_StartedAt = 0;
}

} // namespace livingworld
