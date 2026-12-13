#include "StdInc.h"

#include "LivingWorldGarageDebugModule.h"
#include "extensions/LivingWorld/TransportCatalog.h"
#include "extensions/LivingWorld/ExpandedTransportCatalog.h"
#include "Entity.h"
#include "PlayerPed.h"
#include "Timer.h"
#include <cmath>

#include <imgui.h>

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace {
constexpr auto RegisterFleetRef = [](auto*& p) {
    if (!p) return;
    CEntity::SafeRegisterRef(p);
    // RegisterReference can fail silently when GTA's reference pool is full.
    const auto address = reinterpret_cast<CEntity**>(&p);
    for (auto* ref = p->m_pReferences; ref; ref = ref->m_pNext)
        if (ref->m_ppEntity == address) return;
    p = nullptr;
};
constexpr auto ReleaseFleetRef = [](auto*& p) { CEntity::SafeCleanUpRef(p); };
}

LivingWorldGarageDebugModule::LivingWorldGarageDebugModule() {
    s_Fleet = &m_Fleet;
}

LivingWorldGarageDebugModule::~LivingWorldGarageDebugModule() {
    if (s_Fleet == &m_Fleet) s_Fleet = nullptr;
    m_Fleet.ClearAll(ReleaseFleetRef);
    ClearSessionCar();
    ClearCrewPreview();
}

void LivingWorldGarageDebugModule::ClearSessionCar() {
    if (m_SessionCar) ReleaseFleetRef(m_SessionCar);
    m_SessionCar = nullptr;
    m_SessionCarId = 0;
}

void LivingWorldGarageDebugModule::BindSessionCar(CVehicle* car, std::uint32_t id) {
    ClearSessionCar();
    m_SessionCar = car;
    RegisterFleetRef(m_SessionCar);
    if (m_SessionCar) m_SessionCarId = id;
}

void LivingWorldGarageDebugModule::ClearCrewPreview() {
    m_CrewPreview.Release(nullptr, m_CrewPreviewHome, false);
    m_CrewPreviewHome = livingworld::HouseActivityPolicy{};
    m_CrewPreviewArea = 0;
}

void LivingWorldGarageDebugModule::UpdateCrewPreview() {
    if (!m_CrewPreview.Active()) return;
    auto* player = FindPlayerPed();
    if (!player || !player->IsAlive() || player->bInVehicle ||
        player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN || CTheScripts::IsPlayerOnAMission() ||
        static_cast<int>(player->GetAreaCode()) != m_CrewPreviewArea) {
        ClearCrewPreview();
        return;
    }
    const auto position = player->GetPosition();
    const auto anchor = m_CrewPreviewHome.Home();
    const float dx = position.x - anchor[0], dy = position.y - anchor[1];
    if (dx * dx + dy * dy > 30.f * 30.f || std::fabs(position.z - anchor[2]) > 4.f) {
        ClearCrewPreview();
        return;
    }
    m_CrewPreview.Update(FindPlayerPed(), m_CrewPreviewHome,
        static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
    if (!m_CrewPreview.Active()) ClearCrewPreview();
}

void LivingWorldGarageDebugModule::StartCrewPreview() {
    using namespace livingworld;
    if (m_CrewPreview.Active() || m_FacilitySandbox.Active() ||
        m_FacilityInterior.AmphibiousActive(m_FacilitySandbox)) return;
    auto* player = FindPlayerPed();
    if (!player || !player->IsAlive() || player->bInVehicle ||
        player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN || CTheScripts::IsPlayerOnAMission()) return;
    const auto room = m_FacilityInterior.Room(m_FacilitySandbox);
    // Only ordinary indoor-style social spaces are previewable. No military actors.
    HouseStation station{};
    switch (room) {
    case FacilityRoom::Lounge: station = HouseStation::Lounge; break;
    case FacilityRoom::Quarters: station = HouseStation::Bedroom; break;
    case FacilityRoom::Canteen: station = HouseStation::DiningRoom; break;
    case FacilityRoom::Recreation: station = HouseStation::VideoGames; break;
    case FacilityRoom::Briefing: station = HouseStation::ExecutiveMeeting; break;
    default: return;
    }
    const auto population = m_FacilityInterior.Occupancy(m_FacilitySandbox, room);
    if (population <= 0) return;
    const auto position = player->GetPosition();
    const std::array<float, 3> point{position.x, position.y, position.z};
    ClearCrewPreview();
    if (!m_CrewPreviewHome.SetHome(point) || !m_CrewPreviewHome.AddSpot(station, point)) {
        ClearCrewPreview();
        return;
    }
    m_CrewPreviewArea = static_cast<int>(player->GetAreaCode());
    // Reuse the existing collision-checked civilian guest factory. One live
    // actor per manually chosen station in this initial preview.
    if (!m_CrewPreview.PopulateTo(player, m_CrewPreviewHome,
        static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 1)) ClearCrewPreview();
}

void LivingWorldGarageDebugModule::Update() {
    m_Fleet.Prune(ReleaseFleetRef);
    UpdateCrewPreview();
}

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
        if (m_GarageReadOnly) {
            ImGui::TextWrapped("GARAGE RECOVERY: invalid saved data detected. Original records are preserved verbatim on save. Editing is disabled. Make a backup and repair DebugModules.json.");
        }
        ImGui::BeginDisabled(m_GarageReadOnly);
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
                    BindSessionCar(vehicle, *registered);
                    m_Status = "Metadata recorded; parking identity tracked for this session only if reference registered.";
                } else {
                    m_Status = "Invalid name/plate/garage, duplicate plate or garage registry full.";
                }
            } else {
                m_Status = "CJ must be in a vehicle.";
            }
        }

        if (ImGui::CollapsingHeader("Fictional military facilities (sandbox prototype)")) {
            ImGui::TextWrapped("Session-only simulation. No world actors, actual aircraft or native ship control yet.");
            for (std::size_t i = 0; i < livingworld::FictionalFacilities.size(); ++i) {
                const auto& spec = livingworld::FictionalFacilities[i];
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Button(spec.name.data()) && !m_FacilityInterior.AmphibiousActive(m_FacilitySandbox)) {
                    if (m_FacilitySandbox.Select(i)) ClearCrewPreview();
                }
                ImGui::PopID();
            }
            const auto& spec = m_FacilitySandbox.Spec();
            const auto crew = m_FacilitySandbox.Crew();
            ImGui::Text("Facility: %s", spec.name.data());
            ImGui::Text("Pilots %d | technicians %d | deck crew %d | services %d",
                crew.pilots, crew.technicians, crew.deckCrew, crew.services);
            ImGui::Text("Aircraft parked %d | in flight %d | points %d",
                m_FacilitySandbox.Parked(), m_FacilitySandbox.Airborne(), m_FacilitySandbox.Score());
            ImGui::Text("Shift: %s | arcade control: %s | activity: %d",
                m_FacilitySandbox.Night() ? "night" : "day",
                m_FacilitySandbox.Controlled() ? "player" : "facility",
                static_cast<int>(m_FacilitySandbox.Activity()));
            if (ImGui::TreeNode("Individual simulated crew roster")) {
                static constexpr const char* roleNames[]{"Pilot", "Technician", "Deck crew", "Services"};
                static constexpr const char* dutyNames[]{"Rest", "Standby", "Flight", "Maintenance", "Deck service", "Support"};
                if (ImGui::BeginChild("FacilityCrewRoster", {0.f, 180.f}, true)) {
                    for (int i = 0; i < m_FacilitySandbox.CrewCount(); ++i) {
                        const auto member = m_FacilitySandbox.CrewAt(i);
                        const auto room = livingworld::CrewRoom(spec, member);
                        const auto location = livingworld::ValidRoom(room) ? livingworld::FacilityRoomNames[static_cast<std::size_t>(room)] : std::string_view{"Away from interior"};
                        ImGui::Text("#%d | %s | %s | %.*s", member.id, roleNames[static_cast<int>(member.role)], dutyNames[static_cast<int>(member.duty)], static_cast<int>(location.size()), location.data());
                    }
                }
                ImGui::EndChild();
                ImGui::TreePop();
            }
            if (ImGui::Button("Change simulated shift") && m_FacilitySandbox.ToggleShift()) ClearCrewPreview();
            if (ImGui::Button("Start flight training") && !m_FacilityInterior.AmphibiousActive(m_FacilitySandbox) && m_FacilitySandbox.StartTraining()) ClearCrewPreview();
            ImGui::SameLine();
            if (ImGui::Button("Simulate takeoff")) m_FacilitySandbox.Launch();
            ImGui::SameLine();
            if (ImGui::Button("Simulate recovery")) m_FacilitySandbox.Recover();
            if (ImGui::Button("Start fictional facility control challenge") && !m_FacilityInterior.AmphibiousActive(m_FacilitySandbox) && m_FacilitySandbox.StartChallenge()) ClearCrewPreview();
            if (m_FacilitySandbox.Activity() == livingworld::FacilityActivity::CaptureChallenge) {
                static constexpr const char* symbols[]{"Circle", "Square", "Star"};
                ImGui::Text("Arcade matching game: select %s", symbols[static_cast<int>(livingworld::ExpectedArcadeSymbol(m_FacilitySandbox))]);
                for (int i=0; i<3; ++i) {
                    if (i) ImGui::SameLine();
                    if (ImGui::Button(symbols[i])) livingworld::SubmitArcadeSymbol(m_FacilitySandbox, static_cast<livingworld::ArcadeSymbol>(i));
                }
            }
            if (ImGui::Button("Cancel activity")) m_FacilitySandbox.Cancel();
            if (ImGui::TreeNode("Interactive virtual interiors and amphibious simulator")) {
                using namespace livingworld;
                auto& rooms = m_FacilityInterior;
                auto& sim = m_FacilitySandbox;
                for (std::size_t i=0; i<FacilityRoomNames.size(); ++i) {
                    const auto room = static_cast<FacilityRoom>(i);
                    if (!RoomAvailable(spec.kind, room)) continue;
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Button(FacilityRoomNames[i].data()) && rooms.Visit(sim, room)) ClearCrewPreview();
                    ImGui::SameLine();
                    ImGui::TextDisabled("%d simulated crew", rooms.Occupancy(sim, room));
                    ImGui::PopID();
                }
                ImGui::Text("Room: %s | energy %d | wellbeing %d | morale %d",
                    FacilityRoomNames[static_cast<std::size_t>(rooms.Room(sim))].data(),
                    rooms.Energy(sim), rooms.Wellbeing(sim), rooms.Morale(sim));
                static constexpr const char* actions[]{"Rest", "Eat", "Checkup", "Inspect", "Briefing", "Recreation", "Talk to crew"};
                for (int i=0; i<7; ++i) {
                    ImGui::PushID(i);
                    if (ImGui::Button(actions[i])) rooms.Act(sim, static_cast<InteriorAction>(i));
                    ImGui::PopID();
                }
                ImGui::Separator();
                ImGui::TextWrapped("Experimental native civilian crew preview: stand in a clear existing game room. Does not place a new facility, create military actors, or bind the art meshes.");
                ImGui::Text("Tracked preview actors: %zu / 1", m_CrewPreview.Count());
                if (ImGui::Button("Preview one room staff actor here")) StartCrewPreview();
                ImGui::SameLine();
                if (ImGui::Button("Release preview actor")) ClearCrewPreview();
                ImGui::Text("Visits %d | inspections %d | briefings %d | conversations %d",
                    rooms.Visits(sim), rooms.Inspections(sim), rooms.Briefings(sim), rooms.Conversations(sim));
                if (rooms.Room(sim) == FacilityRoom::Simulator) {
                    ImGui::TextWrapped("ICON A5-inspired arcade simulator: match environment tokens, not native flight physics.");
                    static constexpr const char* stages[]{"Idle", "Ground", "Air outbound", "Water", "Air return", "Complete"};
                    ImGui::Text("Stage: %s | completed %d", stages[static_cast<int>(rooms.Stage(sim))], rooms.SimulatorCompletions(sim));
                    if (ImGui::Button("Begin amphibious session")) rooms.BeginAmphibious(sim);
                    for (int i=2; i<=5; ++i) {
                        ImGui::PushID(i);
                        if (ImGui::Button(stages[i])) rooms.AdvanceAmphibious(sim, static_cast<AmphibiousStage>(i));
                        ImGui::PopID();
                    }
                    if (ImGui::Button("Cancel amphibious session")) rooms.CancelAmphibious(sim);
                }
                ImGui::TreePop();
            }
        }
        if (ImGui::CollapsingHeader("Extended vehicle catalogue (planning only)")) {
            ImGui::Text("%zu distinct catalogue entries; no installation implied.", livingworld::ExpandedTransportCatalog.size());
            ImGui::TextDisabled("Vehicle data by VehiclesDB (vehiclesdb.com), CC BY 4.0.");
            ImGui::InputText("Search vehicle name, type or ID", m_TransportSearch, sizeof(m_TransportSearch));
            std::size_t matched = 0;
            if (ImGui::BeginChild("ExpandedTransportCatalog", {0.f, 240.f}, true)) {
                for (const auto& entry : livingworld::ExpandedTransportCatalog) {
                    if (!livingworld::MatchesTransport(entry, m_TransportSearch)) continue;
                    if (++matched > 100) continue;
                    ImGui::Text("%.*s | %.*s", static_cast<int>(entry.label.size()), entry.label.data(),
                        static_cast<int>(entry.kind.size()), entry.kind.data());
                    ImGui::TextDisabled("%.*s | candidate only", static_cast<int>(entry.key.size()), entry.key.data());
                }
                ImGui::TextDisabled("%zu matches; first 100 shown. Refine the search.", matched);
            }
            ImGui::EndChild();
        }
        if (ImGui::CollapsingHeader("Modern transport design catalogue (not installed status)")) {
            ImGui::TextWrapped("Candidate donor slots only. A modern name does not prove a replacement is installed. Experimental models require compatibility review.");
            if (ImGui::BeginChild("TransportCatalog", {0.f, 180.f}, true)) {
                for (const auto& entry : livingworld::TransportCandidates) {
                    ImGui::Text("%d | %.*s | %.*s%s", entry.modelId,
                        static_cast<int>(entry.target.size()), entry.target.data(),
                        static_cast<int>(entry.category.size()), entry.category.data(),
                        entry.experimental ? " [experimental]" : "");
                }
            }
            ImGui::EndChild();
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
            if (const auto* binding = m_Fleet.Find(record.id)) {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", binding->car && binding->driver &&
                    binding->driver->IsAlive() && binding->car->m_pDriver == binding->driver
                    ? "[DRIVER LINKED]" : "[DRIVER UNAVAILABLE]");
            }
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
            m_Fleet.Clear(toRemove, ReleaseFleetRef);
            if (m_SessionCarId == toRemove) ClearSessionCar();
            m_Garage.Remove(toRemove);
            if (m_SelectedId == toRemove) m_SelectedId = 0;
            m_Status = "Registration removed; no live GTA vehicle was deleted.";
        }
        ImGui::Separator();
        ImGui::TextWrapped("Session fleet: explicitly link the selected record to CJ's current car and its recruited driver. Model match is required; the saved plate is metadata, not proof of identity.");
        if (ImGui::Button("Link current car and chauffeur to selected record")) {
            auto* player = FindPlayerPed();
            auto* car = FindPlayerVehicle(0, true);
            const livingworld::GarageVehicle* record = nullptr;
            for (const auto& candidate : m_Garage.Records())
                if (candidate.id == m_SelectedId) { record = &candidate; break; }
            m_Fleet.Prune(ReleaseFleetRef);
            if (player && player->IsAlive() && car && player->bInVehicle &&
                player->m_pVehicle == car && car->IsAutomobile() && car->m_pDriver &&
                car->m_pDriver != player && car->m_pDriver->IsAlive() &&
                player->GetPlayerGroup().GetMembership().IsFollower(car->m_pDriver) &&
                !CTheScripts::IsPlayerOnAMission() && player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN &&
                static_cast<int>(player->GetAreaCode()) == 0 &&
                static_cast<int>(car->GetAreaCode()) == 0 && !car->vehicleFlags.bEngineBroken &&
                car->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f) &&
                record && record->modelId == static_cast<int>(car->GetModelIndex()) &&
                m_Fleet.Bind(record->id, car, car->m_pDriver, RegisterFleetRef, ReleaseFleetRef)) {
                m_Status = "Session fleet binding recorded. Exit the car before requesting service.";
            } else m_Status = "Select a matching unlinked record, then sit as passenger of a stopped car with a live recruited driver. No duplicate driver or car.";
        }
        if (ImGui::Button("Unlink selected fleet binding")) {
            m_Status = m_Fleet.Clear(m_SelectedId, ReleaseFleetRef)
                ? "Session binding cleared; convoy ownership unchanged." : "No selected binding.";
        }
        ImGui::TextDisabled("Live references reset on reload. Existing vehicle metadata is saved as before.");
        ImGui::Separator();
        if (ImGui::Button("Mark this session's linked car parked")) {
            auto* car = FindPlayerVehicle(0, true);
            const auto* binding = m_Fleet.Find(m_SelectedId);
            const bool same = car && ((car == m_SessionCar && m_SelectedId == m_SessionCarId) ||
                (binding && binding->car == car));
            if (same) {
                const auto p = car->GetPosition();
                const bool stationary = car->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f);
                m_Status = m_Garage.MarkParked(m_SelectedId, static_cast<int>(car->GetModelIndex()),
                    {p.x, p.y, p.z}, stationary, CTheScripts::IsPlayerOnAMission(), true)
                    ? "New parking position recorded; vehicle is not physically saved or frozen."
                    : "Stop the linked car and exit scripted missions.";
            } else {
                m_Status = "Use the exact car registered or explicitly fleet-linked during this session.";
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
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Metadata is auto-saved by GTA Reversed DebugModules.json.");
    }
    ImGui::End();
}

json LivingWorldGarageDebugModule::Serialize() const {
    if (m_GarageReadOnly) {
        // Never overwrite unreadable garage data with an empty registry.
        return m_UnreadableGarageState;
    }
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
    return json{{"open", m_IsOpen}, {"nextId", m_Garage.NextId()},
                {"vehicles", std::move(records)}};
}

void LivingWorldGarageDebugModule::Deserialize(const json& state) {
    ClearCrewPreview();
    m_FacilitySandbox = livingworld::FacilitySandbox{}; // Explicitly session-only.
    ClearSessionCar();
    m_Fleet.ClearAll(ReleaseFleetRef);
    // Restore UI visibility independently from vehicle record validation.
    if (state.is_object()) {
        if (const auto it = state.find("open"); it != state.end() && it->is_boolean()) {
            m_IsOpen = it->get<bool>();
        }
    }

    auto reject = [this, &state]() {
        // Preserve the full original object, including future schema fields.
        // On the next DoSerializeModules() call, return these exact records.
        m_GarageReadOnly = true;
        m_UnreadableGarageState = state;
        m_Status = "Invalid garage save: raw data preserved, editing disabled. Back up DebugModules.json.";
    };

    if (!state.is_object()) {
        reject();
        return;
    }

    std::vector<livingworld::GarageVehicle> records;
    std::uint32_t nextId = 0; // 0 is only used for legacy saves without nextId.
    try {
        if (const auto nextIt = state.find("nextId"); nextIt != state.end()) {
            if (!nextIt->is_number_integer()) {
                reject();
                return;
            }
            const auto v = nextIt->get<std::int64_t>();
            if (v <= 0 || v > 1'000'001) {
                reject();
                return;
            }
            nextId = static_cast<std::uint32_t>(v);
        }
        if (const auto recordsIt = state.find("vehicles"); recordsIt != state.end()) {
            if (!recordsIt->is_array() ||
                recordsIt->size() > livingworld::GarageRegistry::MaxRecords) {
                reject();
                return;
            }
            for (const auto& data : *recordsIt) {
                if (!data.is_object()) {
                    reject();
                    return;
                }
                records.push_back(livingworld::GarageVehicle{
                    data.at("id").get<std::uint32_t>(),
                    data.at("model").get<int>(),
                    data.at("nickname").get<std::string>(),
                    data.at("plate").get<std::string>(),
                    data.at("garage").get<std::string>(),
                    data.at("position").get<std::array<float, 3>>()
                });
                if (const auto parkedIt = data.find("parked"); parkedIt != data.end()) {
                    if (!parkedIt->is_boolean()) {
                        reject();
                        return;
                    }
                    records.back().parkedAtSavedSpot = parkedIt->get<bool>();
                }
                // Backwards compatible with older entries without cargo.
                if (const auto cargoIt = data.find("cargo"); cargoIt != data.end()) {
                    if (!cargoIt->is_array() ||
                        cargoIt->size() > livingworld::GarageRegistry::MaxTrunkItemTypes) {
                        reject();
                        return;
                    }
                    for (const auto& item : *cargoIt) {
                        if (!item.is_object()) {
                            reject();
                            return;
                        }
                        const auto& amount = item.at("quantity");
                        if (!amount.is_number_integer()) {
                            reject();
                            return;
                        }
                        const auto amountValue = amount.get<std::int64_t>();
                        if (amountValue <= 0 ||
                            amountValue > livingworld::GarageRegistry::MaxTrunkQuantity) {
                            reject();
                            return;
                        }
                        records.back().trunk.push_back(livingworld::TrunkItem{
                            item.at("name").get<std::string>(),
                            static_cast<std::uint16_t>(amountValue)
                        });
                    }
                }
            }
        } else if (nextId != 0) {
            // A persisted counter without a vehicle collection is unexpected.
            reject();
            return;
        }
    } catch (const json::exception&) {
        reject();
        return;
    }

    // One bad record must not cause an empty save to replace the original.
    if (!m_Garage.Restore(std::move(records), nextId)) {
        reject();
        return;
    }
    m_GarageReadOnly = false;
    m_UnreadableGarageState = json{};
    m_Status = "Garage data validated and loaded.";
}
