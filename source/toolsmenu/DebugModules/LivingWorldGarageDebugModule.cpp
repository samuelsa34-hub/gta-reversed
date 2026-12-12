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
            if (record.parkedAtSavedSpot) {
                ImGui::SameLine();
                ImGui::TextDisabled("[PARKED RECORD]");
            }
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
        if (ImGui::Button("Mark current car parked near saved spot")) {
            if (auto* car = FindPlayerVehicle(0, true)) {
                const auto p = car->GetPosition();
                const bool stationary = car->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f);
                m_Status = m_Garage.MarkParked(m_SelectedId, static_cast<int>(car->GetModelIndex()),
                    {p.x, p.y, p.z}, stationary, CTheScripts::IsPlayerOnAMission())
                    ? "Parking position recorded. Vehicle is not physically saved or frozen."
                    : "Select matching registered car within 35m of saved location; stop, exit mission.";
            } else {
                m_Status = "CJ must be in the registered car for parking metadata.";
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Mark selected car unparked")) {
            m_Status = m_Garage.MarkUnparked(m_SelectedId)
                ? "Parking status cleared (no car was moved)." : "Select a registered vehicle first.";
        }
        if (ImGui::Button("Assign garage to selected record")) {
            m_Status = m_Garage.AssignGarage(m_SelectedId, m_GarageName)
                ? "Garage assignment saved in the registry."
                : "Select a registered vehicle and enter a valid garage label.";
        }
        ImGui::Separator();
        ImGui::TextDisabled("Trunk manifest: records only, no game-world item transfers.");
        ImGui::InputText("Trunk item", m_TrunkItem, sizeof(m_TrunkItem));
        ImGui::InputInt("Trunk quantity", &m_TrunkQuantity);
        if (ImGui::Button("Record trunk items")) {
            if (m_TrunkQuantity > 0 && m_TrunkQuantity <= livingworld::GarageRegistry::MaxTrunkQuantity &&
                m_Garage.AddTrunkItem(m_SelectedId, m_TrunkItem, static_cast<std::uint16_t>(m_TrunkQuantity))) {
                m_Status = "Cargo metadata saved for the selected vehicle.";
            } else {
                m_Status = "Select vehicle; enter a valid item and quantity (1-99).";
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Remove trunk items")) {
            if (m_TrunkQuantity > 0 && m_TrunkQuantity <= livingworld::GarageRegistry::MaxTrunkQuantity &&
                m_Garage.RemoveTrunkItem(m_SelectedId, m_TrunkItem, static_cast<std::uint16_t>(m_TrunkQuantity))) {
                m_Status = "Cargo metadata reduced for the selected vehicle.";
            } else {
                m_Status = "Selected cargo item or amount is unavailable.";
            }
        }
        for (const auto& vehicle : m_Garage.Records()) {
            if (vehicle.id != m_SelectedId) continue;
            for (const auto& item : vehicle.trunk) {
                ImGui::BulletText("%s : %u", item.name.c_str(), static_cast<unsigned>(item.quantity));
            }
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
        json cargo = json::array();
        for (const auto& item : record.trunk) {
            cargo.push_back({{"name", item.name}, {"quantity", item.quantity}});
        }
        records.push_back({
            {"id", record.id},
            {"model", record.modelId},
            {"nickname", record.nickname},
            {"plate", record.plate},
            {"garage", record.garage},
            {"position", record.lastPosition},
            {"cargo", std::move(cargo)},
            {"parked", record.parkedAtSavedSpot}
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
                if (const auto parkedIt = data.find("parked"); parkedIt != data.end()) {
                    if (!parkedIt->is_boolean()) return;
                    records.back().parkedAtSavedSpot = parkedIt->get<bool>();
                }
                // Missing cargo is accepted for backwards compatibility with step 8.
                if (const auto cargoIt = data.find("cargo"); cargoIt != data.end()) {
                    if (!cargoIt->is_array() ||
                        cargoIt->size() > livingworld::GarageRegistry::MaxTrunkItemTypes) return;
                    for (const auto& item : *cargoIt) {
                        if (!item.is_object()) return;
                        records.back().trunk.push_back(livingworld::TrunkItem{
                            item.at("name").get<std::string>(),
                            item.at("quantity").get<std::uint16_t>()
                        });
                    }
                }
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
