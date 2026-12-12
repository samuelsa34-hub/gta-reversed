#include "StdInc.h"
#include "LivingWorldHouseDebugModule.h"
#include "extensions/LivingWorld/HouseSocialRuntime.h"
#include "PlayerPed.h"

#include <imgui.h>
#include <array>
#include <cstdint>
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
    return std::fabs(p.z - centre[2]) <= 12.f && dx * dx + dy * dy <= sq(50.f);
}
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
    if (!m_PartyEnabled || m_ReadOnly) return;
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    if (!m_HasDispatched || static_cast<std::uint32_t>(now - m_LastDispatchMs) >= 30'000u) {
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
            if (auto* player = FindPlayerPed(); player && !player->bInVehicle && !CTheScripts::IsPlayerOnAMission()) {
                const auto p = player->GetPosition();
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
        constexpr const char* labels[] = {"Lounge", "TV", "Games", "Kitchen", "Music/party", "Workout", "Computer"};
        ImGui::Combo("Station type", &m_StationType, labels, 7);
        if (ImGui::Button("Mark station at CJ's position")) {
            if (auto* player = FindPlayerPed(); player && !player->bInVehicle
                && !CTheScripts::IsPlayerOnAMission() && NearHouse(player, m_House)) {
                const auto p = player->GetPosition();
                const auto id = m_House.AddSpot(static_cast<HouseStation>(m_StationType), {p.x, p.y, p.z});
                if (id) {
                    m_SelectedSpot = *id;
                    m_Status = "Virtual activity station marked.";
                } else {
                    m_Status = "Too far from home, duplicate station or 12-station limit.";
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
        if (ImGui::Button("Give gang separate house activities now")) {
            const auto sent = AssignFollowers();
            m_Status = sent ? "Native gang activity tasks requested; group AI may override them."
                : "No available recruited followers near the marked house.";
        }
        if (ImGui::Button(m_PartyEnabled ? "Stop local house activity loop" : "Start local house activity loop")) {
            m_PartyEnabled = !m_PartyEnabled;
            m_HasDispatched = false;
            m_Status = m_PartyEnabled ? "Local NPC activities run while CJ is nearby. No remote simulation."
                : "Automatic house activity requests stopped.";
        }
        if (ImGui::Button("CJ: use selected nearby station")) {
            const auto* spot = m_House.Find(m_SelectedSpot);
            m_Status = spot && RequestPlayerHouseActivity(FindPlayerPed(), *spot)
                ? "Native CJ ambient action requested (not a functional 3D object)."
                : "Select a station, stand within 3m, and exit any mission.";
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
            if (id <= 0 || id > 10000 || type < 0 || type > static_cast<int>(HouseStation::Computer)) {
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

