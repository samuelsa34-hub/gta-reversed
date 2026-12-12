#include "StdInc.h"

#include "LivingWorldGarageDebugModule.h"

#include <imgui.h>

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

void LivingWorldGarageDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Garage", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldGarageDebugModule::RenderWindow() {
    if (!m_IsOpen) return;

    ImGui::SetNextWindowSize({540.0f, 400.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Vehicle Registry (experimental)", &m_IsOpen)) {
        ImGui::TextWrapped("Saves vehicle records only: it does not store or respawn actual GTA cars.");
        ImGui::Text("Registered vehicles: %zu / %zu",
                    m_Garage.Records().size(), livingworld::GarageRegistry::MaxRecords);
        ImGui::InputText("Nickname", m_Nickname, sizeof(m_Nickname));
        ImGui::InputText("Plate (A-Z, 0-9, -)", m_Plate, sizeof(m_Plate));
        ImGui::InputText("Garage label", m_GarageName, sizeof(m_GarageName));

        if (ImGui::Button("Register vehicle CJ is in")) {
            if (CTheScripts::IsPlayerOnAMission()) {
                m_Status = "Registration disabled during missions.";
            } else if (auto* vehicle = FindPlayerVehicle(0, true)) {
                const auto& position = vehicle->GetPosition();
                const auto registered = m_Garage.Register(
                    static_cast<int>(vehicle->GetModelIndex()),
                    m_Nickname,
                    m_Plate,
                    m_GarageName,
                    {position.x, position.y, position.z}
                );
                if (registered) {
                    m_SelectedId = *registered;
                    m_Status = "Metadata recorded; vehicle is NOT stored or protected in game.";
                } else {
                    m_Status = "Invalid name/plate/garage, duplicate plate or garage registry full.";
                }
            } else {
                m_Status = "CJ must be in a vehicle.";
            }
        }

        ImGui::Separator();
        std::uint32_t toRemove{};
        for (const auto& record : m_Garage.Records()) {
            ImGui::PushID(static_cast<int>(record.id));
            const bool selected = m_SelectedId == record.id;
            if (ImGui::Selectable(record.nickname.c_str(), selected)) {
                m_SelectedId = record.id;
            }
            ImGui::SameLine();
            ImGui::TextDisabled("#%u / model %d / %s / %s",
                                static_cast<unsigned>(record.id), record.modelId,
                                record.plate.c_str(), record.garage.c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("Forget")) {
                toRemove = record.id;
            }
            ImGui::PopID();
        }
        if (toRemove) {
            m_Garage.Remove(toRemove);
            if (m_SelectedId == toRemove) m_SelectedId = 0;
            m_Status = "Registration removed; no live GTA vehicle was deleted.";
        }
        if (ImGui::Button("Assign garage to selected record")) {
            m_Status = m_Garage.AssignGarage(m_SelectedId, m_GarageName)
                ? "Garage assignment saved in the registry."
                : "Select a registered vehicle and enter a valid garage label.";
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Metadata is auto-saved by GTA Reversed DebugModules.json.");
    }
    ImGui::End();
}

json LivingWorldGarageDebugModule::Serialize() const {
    json records = json::array();
    for (const auto& record : m_Garage.Records()) {
        records.push_back({
            {"id", record.id},
            {"model", record.modelId},
            {"nickname", record.nickname},
            {"plate", record.plate},
            {"garage", record.garage},
            {"position", record.lastPosition}
        });
    }
    return json{{"open", m_IsOpen}, {"vehicles", std::move(records)}};
}

void LivingWorldGarageDebugModule::Deserialize(const json& state) {
    if (!state.is_object()) return;
    if (const auto recordsIt = state.find("vehicles"); recordsIt != state.end()) {
        if (!recordsIt->is_array() || recordsIt->size() > livingworld::GarageRegistry::MaxRecords) return;
        std::vector<livingworld::GarageVehicle> records;
        try {
            for (const auto& data : *recordsIt) {
                if (!data.is_object()) return;
                records.push_back(livingworld::GarageVehicle{
                    data.at("id").get<std::uint32_t>(),
                    data.at("model").get<int>(),
                    data.at("nickname").get<std::string>(),
                    data.at("plate").get<std::string>(),
                    data.at("garage").get<std::string>(),
                    data.at("position").get<std::array<float, 3>>()
                });
            }
        } catch (const json::exception&) {
            return;
        }
        if (!m_Garage.Restore(std::move(records))) return;
    }
    if (const auto openIt = state.find("open"); openIt != state.end() && openIt->is_boolean()) {
        m_IsOpen = openIt->get<bool>();
    }
}
