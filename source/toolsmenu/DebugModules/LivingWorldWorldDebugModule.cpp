#include "StdInc.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"
#include "LivingWorldWorldDebugModule.h"
#include "PlayerPed.h"
#include "extensions/LivingWorld/WorldSavePolicy.h"

#include <imgui.h>

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace livingworld;

void LivingWorldWorldDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Home & Life", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldWorldDebugModule::RenderWindow() {
    if (!m_IsOpen) return;
    if (livingworld::runtime::RenderBlockedWindow("Living World - Home & Life (experimental)", &m_IsOpen)) return;

    ImGui::SetNextWindowSize({580.0f, 520.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Home & Life (experimental)", &m_IsOpen)) {
        ImGui::TextWrapped("Development records only. No new interiors, objects or body meshes are created.");
        if (m_DataReadOnly) {
            ImGui::TextWrapped("HOME & LIFE RECOVERY: invalid saved data. Original JSON is preserved; editing disabled. Back up DebugModules.json.");
        }
        ImGui::BeginDisabled(m_DataReadOnly);
        if (ImGui::BeginTabBar("WorldTabs")) {
            if (ImGui::BeginTabItem("Properties")) {
                RenderProperties();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Gang")) {
                RenderGang();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Daily life")) {
                RenderLifestyle();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Design state auto-saves in DebugModules.json, not GTA save slots.");
    }
    ImGui::End();
}

void LivingWorldWorldDebugModule::RenderProperties() {
    ImGui::Text("Property records: %zu / %zu", m_Properties.Properties().size(), PropertyRegistry::MaxProperties);
    ImGui::InputText("Property name", m_PropertyName, sizeof(m_PropertyName));
    constexpr const char* propertyKinds[] = {"Villa", "Penthouse", "Manor", "Castle"};
    ImGui::Combo("Property type", &m_PropertyKind, propertyKinds, 4);
    if (ImGui::Button("Bookmark CJ position as property entrance")) {
        if (auto* player = FindPlayerPed(); player && !CTheScripts::IsPlayerOnAMission()) {
            const auto p = player->GetPosition();
            const auto id = m_Properties.Register(m_PropertyName,
                static_cast<PropertyKind>(m_PropertyKind), {p.x, p.y, p.z});
            if (id) {
                m_SelectedProperty = *id;
                m_Status = "Property entrance recorded. No 3D building/interior generated.";
            } else {
                m_Status = "Property name/type/coordinates invalid or registry full.";
            }
        } else {
            m_Status = "CJ unavailable or currently in a mission.";
        }
    }

    std::uint32_t toRemove{};
    for (const auto& property : m_Properties.Properties()) {
        ImGui::PushID(static_cast<int>(property.id));
        if (ImGui::Selectable(property.name.c_str(), m_SelectedProperty == property.id)) {
            m_SelectedProperty = property.id;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("#%u %s (%zu rooms)", property.id, PropertyKindName(property.kind), property.rooms.size());
        ImGui::SameLine();
        if (ImGui::SmallButton("Forget")) toRemove = property.id;
        ImGui::PopID();
    }
    if (toRemove) {
        m_Properties.Remove(toRemove);
        if (m_SelectedProperty == toRemove) m_SelectedProperty = 0;
        m_Status = "Property design record removed, no world objects affected.";
    }

    constexpr const char* roomKinds[] = {"Lounge", "Bedroom", "Kitchen", "Gym", "Garage", "Office"};
    ImGui::Combo("Room to add", &m_RoomKind, roomKinds, 6);
    if (ImGui::Button("Add room design")) {
        m_Status = m_Properties.AddRoom(m_SelectedProperty, static_cast<RoomKind>(m_RoomKind))
            ? "Room recorded in property design." : "Select property; max 16 rooms.";
    }
    for (const auto& property : m_Properties.Properties()) {
        if (property.id != m_SelectedProperty) continue;
        ImGui::TextDisabled("Entrance: %.1f, %.1f, %.1f", property.entrance[0], property.entrance[1], property.entrance[2]);
        for (std::size_t i = 0; i < property.rooms.size(); ++i) {
            const auto room = property.rooms[i];
            ImGui::PushID(static_cast<int>(i) + 100);
            ImGui::Text("%zu. %s", i + 1, RoomKindName(room.kind));
            ImGui::SameLine();
            if (ImGui::SmallButton(room.lightsOn ? "Lights on" : "Lights off")) {
                m_Properties.SetRoomState(property.id, i, !room.lightsOn, room.doorLocked, room.entertainmentOn);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(room.doorLocked ? "Locked" : "Unlocked")) {
                m_Properties.SetRoomState(property.id, i, room.lightsOn, !room.doorLocked, room.entertainmentOn);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(room.entertainmentOn ? "Device on" : "Device off")) {
                m_Properties.SetRoomState(property.id, i, room.lightsOn, room.doorLocked, !room.entertainmentOn);
            }
            ImGui::PopID();
        }
    }
}

void LivingWorldWorldDebugModule::RenderGang() {
    auto* player = FindPlayerPed();
    if (player) {
        ImGui::Text("CJ's recruited followers: %d / 7",
                    player->GetPlayerGroup().GetMembership().CountMembersExcludingLeader());
        if (ImGui::Button("Gather recruited members around CJ")) {
            if (!CTheScripts::IsPlayerOnAMission()) {
                player->GetPlayerGroup().PlayerGaveCommand_Gather(player);
                m_Status = "Native GTA group gather command sent.";
            } else {
                m_Status = "Cannot override gang behavior during a scripted mission.";
            }
        }
    }
    ImGui::Separator();
    ImGui::TextWrapped("Plans below are saved design settings, NOT active independent NPC routines.");
    ImGui::SliderInt("Follower plan slot", &m_FollowerSlot, 0, 6);
    constexpr const char* actions[] = {"Follow CJ", "Relax", "Party", "Workout", "Guard", "Sleep"};
    ImGui::Combo("Day (08:00-21:59)", &m_DayActivity, actions, 6);
    ImGui::Combo("Night (22:00-07:59)", &m_NightActivity, actions, 6);
    if (ImGui::Button("Save gang activity plan")) {
        m_Status = m_Gang.Assign(static_cast<std::size_t>(m_FollowerSlot),
            static_cast<GangActivity>(m_DayActivity), static_cast<GangActivity>(m_NightActivity))
            ? "Gang routine design saved." : "Invalid follower slot/activity.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear plan")) {
        m_Gang.Clear(static_cast<std::size_t>(m_FollowerSlot));
        m_Status = "Follower activity plan cleared.";
    }
    for (std::size_t i = 0; i < GangRoutine::MaxFollowers; ++i) {
        const auto& plan = m_Gang.Plans()[i];
        ImGui::TextDisabled("Slot %zu: %s", i + 1, plan.enabled ? GangActivityName(plan.daytime) : "not configured");
    }
}

void LivingWorldWorldDebugModule::RenderLifestyle() {
    ImGui::TextWrapped("Activity tracker: records practice time only. CJ physique and GTA stats remain unchanged.");
    constexpr const char* devices[] = {"Phone", "Tablet", "Computer", "TV", "Headphones"};
    constexpr const char* workouts[] = {"Cardio", "Strength", "Mobility"};
    ImGui::InputInt("Minutes per action", &m_Minutes);
    ImGui::Combo("Device", &m_Device, devices, 5);
    if (ImGui::Button("Log device use")) {
        m_Status = m_Minutes > 0 && m_Lifestyle.UseDevice(static_cast<SmartDevice>(m_Device), static_cast<std::uint32_t>(m_Minutes))
            ? "Device use recorded (no interactive 3D device)." : "Select a duration from 1 to 120 minutes.";
    }
    ImGui::Combo("Exercise", &m_Workout, workouts, 3);
    if (ImGui::Button("Log exercise")) {
        m_Status = m_Minutes > 0 && m_Lifestyle.Train(static_cast<WorkoutKind>(m_Workout), static_cast<std::uint32_t>(m_Minutes))
            ? "Training logged (no exercise animation/body morph)." : "Select a duration from 1 to 120 minutes.";
    }
    ImGui::Separator();
    ImGui::Text("Prototype fitness level: %u", m_Lifestyle.FitnessLevel());
    for (int i = 0; i < 5; ++i) {
        ImGui::TextDisabled("%s: %u minutes", devices[i], m_Lifestyle.State().deviceMinutes[i]);
    }
    for (int i = 0; i < 3; ++i) {
        ImGui::TextDisabled("%s: %u minutes", workouts[i], m_Lifestyle.State().workoutMinutes[i]);
    }
}

json LivingWorldWorldDebugModule::Serialize() const {
    if (m_DataReadOnly) return m_UnreadableData;
    json properties = json::array();
    for (const auto& p : m_Properties.Properties()) {
        json rooms = json::array();
        for (const auto& room : p.rooms) {
            rooms.push_back({{"kind", static_cast<int>(room.kind)}, {"lights", room.lightsOn},
                             {"locked", room.doorLocked}, {"device", room.entertainmentOn}});
        }
        properties.push_back({{"id", p.id}, {"name", p.name}, {"kind", static_cast<int>(p.kind)},
                              {"entrance", p.entrance}, {"rooms", std::move(rooms)}});
    }
    json gang = json::array();
    for (const auto& plan : m_Gang.Plans()) {
        gang.push_back({{"day", static_cast<int>(plan.daytime)},
                        {"night", static_cast<int>(plan.nighttime)}, {"enabled", plan.enabled}});
    }
    return json{{"open", m_IsOpen}, {"properties", std::move(properties)},
                {"gang", std::move(gang)},
                {"devices", m_Lifestyle.State().deviceMinutes},
                {"workouts", m_Lifestyle.State().workoutMinutes}};
}

namespace {

// Read the actual stored integer BEFORE converting to an 8-bit enum or a
// 32-bit counter. json::get<Enum>() would silently truncate e.g. 256 to 0.
bool ReadCode(const json& v, std::int64_t maximum, int& out) {
    if (!v.is_number_integer()) return false;
    const auto value = v.get<std::int64_t>();
    if (!livingworld::IsWorldSaveIntegerInRange(value, maximum)) return false;
    out = static_cast<int>(value);
    return true;
}

bool ReadField(const json& object, const char* field, std::int64_t maximum, int& out) {
    if (!object.is_object()) return false;
    const auto it = object.find(field);
    return it != object.end() && ReadCode(*it, maximum, out);
}

template<std::size_t N>
bool ReadMinutesArray(const json& source, std::array<std::uint32_t, N>& out) {
    if (!source.is_array() || source.size() != N) return false;
    for (std::size_t i = 0; i < N; ++i) {
        int value{};
        if (!ReadCode(source[i], livingworld::LifestyleProgress::MaxTotalMinutes, value)) return false;
        out[i] = static_cast<std::uint32_t>(value);
    }
    return true;
}

} // namespace

void LivingWorldWorldDebugModule::Deserialize(const json& state) {
    // Restore visibility independently; invalid records must not hide a
    // warning or cause an empty autosave to destroy the user's records.
    if (state.is_object()) {
        if (const auto it = state.find("open"); it != state.end() && it->is_boolean()) {
            m_IsOpen = it->get<bool>();
        }
    }

    auto reject = [this, &state]() {
        m_DataReadOnly = true;
        m_UnreadableData = state; // Full original module JSON, including future fields.
        m_Status = "Invalid Home & Life state: raw JSON preserved, editing disabled. Make a backup.";
    };
    if (!state.is_object()) {
        reject();
        return;
    }
    auto newProperties = m_Properties;
    auto newGang = m_Gang;
    auto newLifestyle = m_Lifestyle;
    try {
        if (auto it = state.find("properties"); it != state.end()) {
            if (!it->is_array() || it->size() > PropertyRegistry::MaxProperties) {
                reject();
                return;
            }
            std::vector<PropertyRecord> properties;
            for (const auto& p : *it) {
                int id{}, kind{};
                if (!ReadField(p, "id", 10000, id) || id == 0 ||
                    !ReadField(p, "kind", static_cast<int>(PropertyKind::Castle), kind)) {
                    reject();
                    return;
                }
                PropertyRecord record{static_cast<std::uint32_t>(id), p.at("name").get<std::string>(),
                    static_cast<PropertyKind>(kind), p.at("entrance").get<std::array<float, 3>>(), {}};
                const auto& rooms = p.at("rooms");
                if (!rooms.is_array() || rooms.size() > PropertyRegistry::MaxRooms) {
                    reject();
                    return;
                }
                for (const auto& room : rooms) {
                    int roomKind{};
                    if (!ReadField(room, "kind", static_cast<int>(RoomKind::Office), roomKind)) {
                        reject();
                        return;
                    }
                    record.rooms.push_back(RoomRecord{static_cast<RoomKind>(roomKind),
                        room.at("lights").get<bool>(), room.at("locked").get<bool>(),
                        room.at("device").get<bool>()});
                }
                properties.push_back(std::move(record));
            }
            if (!newProperties.Restore(properties)) {
                reject();
                return;
            }
        }
        if (auto it = state.find("gang"); it != state.end()) {
            if (!it->is_array() || it->size() != GangRoutine::MaxFollowers) {
                reject();
                return;
            }
            std::array<GangMemberPlan, GangRoutine::MaxFollowers> plans{};
            for (std::size_t i = 0; i < plans.size(); ++i) {
                const auto& p = (*it)[i];
                int day{}, night{};
                if (!ReadField(p, "day", static_cast<int>(GangActivity::Sleep), day) ||
                    !ReadField(p, "night", static_cast<int>(GangActivity::Sleep), night)) {
                    reject();
                    return;
                }
                plans[i] = GangMemberPlan{static_cast<GangActivity>(day),
                    static_cast<GangActivity>(night), p.at("enabled").get<bool>()};
            }
            if (!newGang.Restore(plans)) {
                reject();
                return;
            }
        }
        if (state.contains("devices") || state.contains("workouts")) {
            if (!state.contains("devices") || !state.contains("workouts")) {
                reject();
                return;
            }
            LifestyleSnapshot progress{};
            if (!ReadMinutesArray(state.at("devices"), progress.deviceMinutes) ||
                !ReadMinutesArray(state.at("workouts"), progress.workoutMinutes) ||
                !newLifestyle.Restore(progress)) {
                reject();
                return;
            }
        }
    } catch (const json::exception&) {
        reject();
        return;
    }
    // Apply all parts together, only after complete validation.
    m_Properties = std::move(newProperties);
    m_Gang = newGang;
    m_Lifestyle = newLifestyle;
    m_DataReadOnly = false;
    m_UnreadableData = json{};
    m_SelectedProperty = 0;
    m_Status = "Home & Life data validated and loaded.";
}
