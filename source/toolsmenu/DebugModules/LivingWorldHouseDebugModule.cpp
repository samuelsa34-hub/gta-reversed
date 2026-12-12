#include "StdInc.h"
#include "LivingWorldHouseDebugModule.h"
#include "extensions/LivingWorld/HouseSocialRuntime.h"
#include "extensions/LivingWorld/HomeGuestPolicy.h"
#include "Pools/Pools.h"
#include "Pools/ObjectPool.h"
#include "Object.h"
#include "Entity.h"
#include "PlayerPed.h"

#include <imgui.h>
#include <array>
#include <iterator>
#include <cstdint>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace livingworld;

namespace {
bool NearHouse(const CPlayerPed* player, const HouseActivityPolicy& house) {
    if (!player || !house.HasHome() || player->bInVehicle) return false;
    const auto p = player->GetPosition();
    const auto centre = house.Home();
    const float dx = p.x - centre[0];
    const float dy = p.y - centre[1];
    return std::fabs(p.z - centre[2]) <= 25.f && dx * dx + dy * dy <= sq(120.f);
}

// Explains why no recruited follower could receive a house task, without
// issuing any task. The most global reason wins (lowest enum value).
std::string ExplainGangRefusal(CPlayerPed* player, const HouseActivityPolicy& house) {
    if (!player) return "Player unavailable.";
    if (!house.HasHome()) return "Mark the house centre first.";
    if (house.Spots().empty()) return "Mark at least one activity station first.";
    if (!NearHouse(player, house)) return "CJ must be on foot within 120m of the house centre.";
    auto worst = HouseTaskBlock::NotEligible;
    bool anyFollower = false;
    std::size_t slot = 0;
    for (auto* follower : player->GetPlayerGroup().GetMembership().GetFollowers()) {
        anyFollower = true;
        const auto& spot = house.Spots()[slot++ % house.Spots().size()];
        const auto block = CheckGangHouseActivity(follower, player, spot);
        if (block != HouseTaskBlock::None && block < worst) worst = block;
    }
    if (!anyFollower) return "Recruit gang members first (no follower in CJ's group).";
    return HouseTaskBlockMessage(worst);
}
}

namespace {
CObject* FindNearestObject(CPlayerPed* player, const HouseSpot& station) {
    auto* pool = GetObjectPool();
    if (!pool || !player || player->bInVehicle) return nullptr;
    CObject* best{};
    float bestDistance = 9.f;
    const auto playerPos = player->GetPosition();
    for (auto& obj : pool->GetAllValid()) {
        if (obj.objectFlags.bDoNotRender || obj.GetAreaCode() != player->GetAreaCode()) continue;
        const auto p = obj.GetPosition();
        const float dx = p.x - playerPos.x;
        const float dy = p.y - playerPos.y;
        const float sx = p.x - station.point[0];
        const float sy = p.y - station.point[1];
        const float distSq = dx * dx + dy * dy;
        if (distSq < bestDistance && sx * sx + sy * sy <= 9.f
            && std::fabs(p.z - playerPos.z) <= 2.f
            && std::fabs(p.z - station.point[2]) <= 2.f) {
            bestDistance = distSq;
            best = &obj;
        }
    }
    return best;
}
}

LivingWorldHouseDebugModule::~LivingWorldHouseDebugModule() {
    ClearBoundObject();
    m_Guests.Release(nullptr, m_House, false);
}

void LivingWorldHouseDebugModule::ClearBoundObject() {
    CEntity::SafeCleanUpRef(m_BoundObject);
    m_BoundObject = nullptr;
    m_BoundSpot = 0;
}

std::size_t LivingWorldHouseDebugModule::AssignFollowers() {
    auto* player = FindPlayerPed();
    if (!player || CTheScripts::IsPlayerOnAMission() || !NearHouse(player, m_House)
        || m_House.Spots().empty()) return 0;
    std::size_t sent = 0;
    std::size_t slot = 0;
    for (auto* follower : player->GetPlayerGroup().GetMembership().GetFollowers()) {
        const auto& spot = m_House.Spots()[slot % m_House.Spots().size()];
        if (RequestGangHouseActivity(follower, player, spot)) ++sent;
        ++slot;
    }
    m_CommandsSent += sent;
    return sent;
}

void LivingWorldHouseDebugModule::Update() {
    if (m_ReadOnly) {
        if (m_Guests.Active()) m_Guests.Release(nullptr, m_House, false);
        return;
    }
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    const bool previouslyActive = m_Guests.Active();
    m_Guests.Update(FindPlayerPed(), m_House, now);
    if (previouslyActive && !m_Guests.Active()) {
        m_Status = "Estate guest session ended; NPC ownership returned to GTA.";
    }
    if (m_Guests.Active() &&
        (!m_HasGuestDispatch || static_cast<std::uint32_t>(now - m_LastGuestDispatchMs) >= 30'000u)) {
        m_LastGuestDispatchMs = now;
        m_HasGuestDispatch = true;
        m_CommandsSent += m_Guests.Dispatch(m_House);
    }
    if (m_PartyEnabled &&
        (!m_HasDispatched || static_cast<std::uint32_t>(now - m_LastDispatchMs) >= 30'000u)) {
        m_LastDispatchMs = now;
        m_HasDispatched = true;
        AssignFollowers();
    }
}

void LivingWorldHouseDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - House Party", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldHouseDebugModule::RenderWindow() {
    if (!m_IsOpen) return;

    ImGui::SetNextWindowSize({540.f, 480.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - House Party (experimental)", &m_IsOpen)) {
        ImGui::TextWrapped("Place virtual stations in an ALREADY reachable building. NPCs use GTA native movement/idle tasks; no 3D furniture is spawned.");
        if (m_ReadOnly) {
            ImGui::TextWrapped("RECOVERY: Invalid House Party save. Original JSON preserved. Editing disabled; back up DebugModules.json.");
        }
        ImGui::BeginDisabled(m_ReadOnly);
        if (ImGui::Button("Set CJ position as house centre")) {
            if (m_Guests.Active()) {
                m_Status = "Release temporary house guests before changing the home.";
            } else if (auto* player = FindPlayerPed(); player && !player->bInVehicle && !CTheScripts::IsPlayerOnAMission()) {
                const auto p = player->GetPosition();
                ClearBoundObject();
                m_House.SetHome({p.x, p.y, p.z});
                m_SelectedSpot = 0;
                m_PartyEnabled = false;
                m_Status = "House centre set. Walk to each reachable activity spot and mark it.";
            } else {
                m_Status = "CJ must be on foot and not in a scripted mission.";
            }
        }
        ImGui::Text("Home: %s | Stations: %zu / %zu", m_House.HasHome() ? "marked" : "not marked",
            m_House.Spots().size(), HouseActivityPolicy::MaxSpots);
        constexpr const char* labels[] = {
            "Lounge", "TV", "PlayStation / gaming", "Kitchen", "Music / party",
            "Gym", "Computer", "Pool", "Poolside loungers", "Ball games",
            "Barbecue", "Dining room", "Bedroom", "Sofa", "Private cinema",
            "Lieutenants office", "Executive meeting", "Garage showroom",
            "Play with dog / pet", "Sauna", "Spa", "Guest suite", "Terrace",
            "Private adult suite (non-explicit)"
        };
        ImGui::Combo("Station type", &m_StationType, labels,
            static_cast<int>(std::size(labels)));
        if (ImGui::Button("Mark station at CJ's position")) {
            if (auto* player = FindPlayerPed(); player && !player->bInVehicle
                && !CTheScripts::IsPlayerOnAMission() && NearHouse(player, m_House)) {
                const auto p = player->GetPosition();
                const auto id = m_House.AddSpot(static_cast<HouseStation>(m_StationType), {p.x, p.y, p.z});
                if (id) {
                    m_SelectedSpot = *id;
                    m_Status = "Virtual activity station marked.";
                } else {
                    m_Status = "Too far from home, duplicate station or 48-station limit.";
                }
            } else {
                m_Status = "Mark a house first. CJ must be nearby, on foot and off mission.";
            }
        }
        for (const auto& spot : m_House.Spots()) {
            ImGui::PushID(static_cast<int>(spot.id));
            if (ImGui::Selectable(HouseStationName(spot.type), m_SelectedSpot == spot.id)) {
                m_SelectedSpot = spot.id;
            }
            ImGui::SameLine();
            ImGui::TextDisabled("#%u (%.1f, %.1f, %.1f)", spot.id,
                spot.point[0], spot.point[1], spot.point[2]);
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::Text("Estate population: %zu / %zu | Gang lieutenants: %zu | Invited civilians: %zu",
            m_Guests.Count(), livingworld::HouseGuestManager::MaxGuests,
            m_Guests.GangCount(), m_Guests.VisitorCount());
        ImGui::TextDisabled("Fill to 12: 4+ stations. Fill to 24: 8+ stations, available NPC pool.");
        if (ImGui::Button("Assign gang lieutenants house activities (30 min)")) {
            const auto sent = m_Guests.Start(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
            m_PartyEnabled = false;
            m_HasGuestDispatch = false;
            m_Status = sent
                ? "Recruited lieutenants assigned activities; they remain in CJ's group."
                : ExplainGangRefusal(FindPlayerPed(), m_House);
        }
        if (ImGui::Button("Fill the house to 12 total guests")) {
            const auto added = m_Guests.PopulateTo(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 12);
            m_HasGuestDispatch = false;
            m_Status = added ? "Built-in GTA civilians invited; count shown above. Real NPC tasks requested."
                : "No new guests: need >=4 activity stations, nearby CJ, off mission, and free ped-pool slots.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Fill the house to 24 guests")) {
            const auto added = m_Guests.PopulateTo(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 24);
            m_HasGuestDispatch = false;
            m_Status = added ? "Additional civilians invited, capped at 24 and engine-safe pool reserve."
                : "No new guests: need >=8 marked stations and sufficient free ped-pool slots.";
        }
        if (ImGui::Button("Release temporary guest activities")) {
            m_Guests.Release(FindPlayerPed(), m_House, true);
            m_Status = "Civilian NPC ownership restored; gang membership unchanged.";
        }
        if (ImGui::Button("Give gang separate house activities now")) {
            const auto sent = AssignFollowers();
            m_Status = sent ? "Native gang activity tasks requested; group AI may override them."
                : ExplainGangRefusal(FindPlayerPed(), m_House);
        }
        if (ImGui::Button(m_PartyEnabled ? "Stop local house activity loop" : "Start local house activity loop")) {
            m_PartyEnabled = !m_PartyEnabled;
            m_HasDispatched = false;
            m_Status = m_PartyEnabled ? "Local NPC activities run while CJ is nearby. No remote simulation."
                : "Automatic house activity requests stopped.";
        }
        ImGui::Separator();
        if (ImGui::Button("Bind nearby physical GTA object to selected station")) {
            const auto* spot = m_House.Find(m_SelectedSpot);
            auto* player = FindPlayerPed();
            if (spot && player && !CTheScripts::IsPlayerOnAMission()) {
                auto* obj = FindNearestObject(player, *spot);
                if (obj) {
                    ClearBoundObject();
                    m_BoundObject = obj;
                    CEntity::SafeRegisterRef(m_BoundObject);
                    m_BoundSpot = spot->id;
                    m_Status = "Bound a real loaded CObject for contextual action in this session.";
                } else {
                    m_Status = "No loaded dynamic CObject near CJ and selected station (static furniture may be buildings).";
                }
            } else {
                m_Status = "Select a station and leave scripted missions first.";
            }
        }
        ImGui::Text("Physical object: %s", m_BoundObject ? "bound to station" : "none");
        if (m_BoundObject) {
            ImGui::TextDisabled("Current GTA object model: %u", m_BoundObject->GetModelIndex());
        }
        if (ImGui::Button("CJ: interact with bound physical object")) {
            auto* player = FindPlayerPed();
            const auto* spot = m_House.Find(m_SelectedSpot);
            bool authorized = false;
            if (player && spot && m_BoundObject) {
                const auto cp = player->GetPosition();
                const auto op = m_BoundObject->GetPosition();
                const float dx = cp.x - op.x;
                const float dy = cp.y - op.y;
                const float sx = op.x - spot->point[0];
                const float sy = op.y - spot->point[1];
                authorized = livingworld::CanUsePhysicalHouseObject({
                    .playerOnFoot = !player->bInVehicle && player->IsAlive(),
                    .missionActive = CTheScripts::IsPlayerOnAMission(),
                    .sameArea = m_BoundObject->GetAreaCode() == player->GetAreaCode(),
                    .boundObjectPresent = true,
                    .matchingStation = m_BoundSpot == spot->id,
                    .playerDistanceSquared = dx * dx + dy * dy,
                    .stationDistanceSquared = sx * sx + sy * sy,
                    .heightDifference = cp.z - op.z
                });
            }
            auto block = HouseTaskBlock::NotEligible;
            if (authorized && RequestPlayerHouseActivity(player, *spot, &block)) {
                m_Status = "Ambient task requested beside the real object (no functional TV/gameplay yet).";
            } else if (authorized && block != HouseTaskBlock::NotEligible) {
                m_Status = HouseTaskBlockMessage(block);
            } else {
                m_Status = "Move near the bound object and station; check area, mission, and object presence.";
            }
        }
        if (ImGui::Button("CJ: use selected nearby station")) {
            const auto* spot = m_House.Find(m_SelectedSpot);
            auto block = HouseTaskBlock::NotEligible;
            if (spot && RequestPlayerHouseActivity(FindPlayerPed(), *spot, &block)) {
                m_Status = "Native CJ ambient action requested (not a functional 3D object).";
            } else if (spot && block != HouseTaskBlock::NotEligible) {
                m_Status = HouseTaskBlockMessage(block);
            } else {
                m_Status = "Select a station, stand within 3m on the same floor.";
            }
        }
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::Text("NPC activity commands sent: %zu", m_CommandsSent);
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Temporary NPC tasks: not a persistent household simulation.");
    }
    ImGui::End();
}

json LivingWorldHouseDebugModule::Serialize() const {
    if (m_ReadOnly) return m_RawState;
    json spots = json::array();
    for (const auto& spot : m_House.Spots()) {
        spots.push_back({{"id", spot.id}, {"type", static_cast<int>(spot.type)}, {"position", spot.point}});
    }
    return json{{"open", m_IsOpen}, {"hasHome", m_House.HasHome()},
                {"centre", m_House.Home()}, {"spots", std::move(spots)},
                {"nextId", m_House.NextId()}};
}

void LivingWorldHouseDebugModule::Deserialize(const json& state) {
    // Never resurrect live NPC sessions or object refs from settings JSON.
    m_Guests.Release(nullptr, m_House, false);
    ClearBoundObject();
    if (state.is_object()) {
        if (auto it = state.find("open"); it != state.end() && it->is_boolean()) {
            m_IsOpen = it->get<bool>();
        }
    }
    auto reject = [this, &state]() {
        m_ReadOnly = true;
        m_RawState = state;
        m_PartyEnabled = false;
        m_Status = "Invalid House Party JSON: preserved in read-only recovery state.";
    };
    if (!state.is_object()) {
        reject();
        return;
    }
    bool hasHome = false;
    std::array<float, 3> centre{};
    std::vector<HouseSpot> spots;
    std::uint32_t nextId = 0;
    try {
        if (!state.contains("hasHome") || !state.at("hasHome").is_boolean()) {
            reject();
            return;
        }
        hasHome = state.at("hasHome").get<bool>();
        centre = state.at("centre").get<std::array<float, 3>>();
        const auto& saved = state.at("spots");
        if (!saved.is_array() || saved.size() > HouseActivityPolicy::MaxSpots) {
            reject();
            return;
        }
        for (const auto& value : saved) {
            if (!value.is_object() || !value.contains("id") || !value.contains("type")
                || !value.at("id").is_number_integer() || !value.at("type").is_number_integer()) {
                reject();
                return;
            }
            const auto id = value.at("id").get<std::int64_t>();
            const auto type = value.at("type").get<std::int64_t>();
            if (id <= 0 || id > 10000 || !IsValidHouseStationValue(type)) {
                reject();
                return;
            }
            spots.push_back({static_cast<std::uint32_t>(id), static_cast<HouseStation>(type),
                             value.at("position").get<std::array<float, 3>>()});
        }
        if (const auto it = state.find("nextId"); it != state.end()) {
            if (!it->is_number_integer()) {
                reject();
                return;
            }
            const auto next = it->get<std::int64_t>();
            if (next < 1 || next > 10001) {
                reject();
                return;
            }
            nextId = static_cast<std::uint32_t>(next);
        }
    } catch (const json::exception&) {
        reject();
        return;
    }
    auto restored = m_House;
    if (!restored.Restore(hasHome, centre, spots, nextId)) {
        reject();
        return;
    }
    m_House = std::move(restored);
    m_ReadOnly = false;
    m_RawState = json{};
    m_PartyEnabled = false; // Never auto-restart NPC actions on load.
    m_SelectedSpot = 0;
}

