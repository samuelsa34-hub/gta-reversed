#include "StdInc.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"

#include "LivingWorldGarageDebugModule.h"
#include "LivingWorldDirectorDebugModule.h"
#include "LivingWorldVehicleDebugModule.h"
#include "extensions/LivingWorld/ConvoyRuntime.h"
#include "Entity.h"
#include "PlayerPed.h"
#include "Automobile.h"
#include "extensions/LivingWorld/ChauffeurService.h"
#include "extensions/LivingWorld/HqConvoyOrder.h"
#include "extensions/LivingWorld/TransportCatalog.h"
#include "extensions/LivingWorld/ExpandedTransportCatalog.h"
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
    m_Cars.ClearAll(ReleaseFleetRef);
    ClearCrewPreview();
}

CVehicle* LivingWorldGarageDebugModule::SelectedCar() const noexcept {
    auto* car = m_Cars.Find(m_SelectedId);
    const auto* fleet = m_Fleet.Find(m_SelectedId);
    if (fleet && fleet->car && car && fleet->car != car) return nullptr;
    return car ? car : fleet ? fleet->car : nullptr;
}

bool LivingWorldGarageDebugModule::BindSessionCar(CVehicle* car, std::uint32_t id) {
    const auto* record = m_Garage.Find(id);
    m_Cars.Prune();
    m_Fleet.Prune(ReleaseFleetRef);
    if (!car || !record || record->modelId != static_cast<int>(car->GetModelIndex())) return false;
    for (const auto& e : m_Fleet.Entries())
        if (e.car && ((e.id == id && e.car != car) || (e.car == car && e.id != id))) return false;
    if (m_Cars.Find(id) == car) return true;
    const bool bound=m_Cars.Bind(id, car, RegisterFleetRef);
    if(bound){m_HaveSample=false;m_PoweredId=0;}
    return bound;
}

void LivingWorldGarageDebugModule::ClearCrewPreview() {
    m_CrewPreview.Release(nullptr, m_CrewPreviewHome, false);
    m_CrewPreviewHome = livingworld::HouseActivityPolicy{};
    m_CrewPreviewArea = 0;
}

void LivingWorldGarageDebugModule::UpdateCrewPreview() {
    if (m_CrewPreview.Pending()) { // LW-007: models were still streaming at start
        m_CrewPreview.PumpPending(FindPlayerPed(), m_CrewPreviewHome, static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
        if (!m_CrewPreview.Active() && !m_CrewPreview.Pending()) {
            ClearCrewPreview();
            return;
        }
    }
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
    m_CrewPreview.SetOwner(livingworld::reservation::Owner::Garage);
    if (!m_CrewPreview.PopulateTo(player, m_CrewPreviewHome,
        static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 1) && !m_CrewPreview.Pending()) ClearCrewPreview();
}

void LivingWorldGarageDebugModule::Simulate() {
    m_Fleet.Prune(ReleaseFleetRef);
    m_Cars.Prune();
    UpdateCrewPreview();
    UpdateVehicleLife();
    UpdatePoweredTrunk();
}

void LivingWorldGarageDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Garage", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldGarageDebugModule::RenderWindow() {
    if (!m_IsOpen) return;
    if (livingworld::runtime::RenderBlockedWindow("Living World - Vehicle Registry (experimental)", &m_IsOpen)) return;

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
            } else if (auto* vehicle = FindPlayerVehicle(0, true);
                       vehicle && FindPlayerPed() && FindPlayerPed()->IsAlive() &&
                       FindPlayerPed()->bInVehicle && FindPlayerPed()->m_pVehicle == vehicle) {
                if (m_Cars.IdOf(vehicle) || std::any_of(m_Fleet.Entries().begin(), m_Fleet.Entries().end(),
                    [vehicle](const auto& e) { return e.car == vehicle; })) {
                    m_Status = "This exact live car is already registered.";
                } else {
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
                    m_Status = BindSessionCar(vehicle, *registered)
                        ? "Record and live vehicle linked."
                        : "Record saved; no live reference available, physical access disabled.";
                } else {
                    m_Status = "Invalid name/plate/garage, duplicate plate or garage registry full.";
                }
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
            if (record.estateBay) ImGui::TextDisabled("Grand Estate bay %u", static_cast<unsigned>(record.estateBay));
            if (record.acquisitionCost) ImGui::TextDisabled("Acquisition cost: $%llu virtual", static_cast<unsigned long long>(record.acquisitionCost));
            ImGui::BeginDisabled(!record.trunk.empty() || record.acquisitionCost != 0);
            if (ImGui::SmallButton("Forget (empty cargo)")) {
                toRemove = record.id;
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        if (toRemove) {
            m_HaveSample=false;m_PoweredId=0;
            m_Fleet.Clear(toRemove, ReleaseFleetRef);
            m_Cars.Clear(toRemove, ReleaseFleetRef);
            m_Garage.Remove(toRemove);
            if (m_SelectedId == toRemove) m_SelectedId = 0;
            m_Status = "Registration removed; no live GTA vehicle was deleted.";
        }
        ImGui::Separator();
        if (ImGui::Button("Relink selected record to CJ's current car")) {
            auto* p = FindPlayerPed();
            auto* car = FindPlayerVehicle(0, true);
            m_Status = p && p->IsAlive() && p->bInVehicle && p->m_pVehicle == car &&
                car && !CTheScripts::IsPlayerOnAMission() && p->GetWantedLevel() == eWantedLevel::WANTED_CLEAN &&
                car->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f) &&
                BindSessionCar(car, m_SelectedId)
                ? "Live identity explicitly confirmed for this session (model match, not plate proof)."
                : "Stop in the matching car; record/car must not already have another identity.";
        }
        if (ImGui::Button("Unlink selected physical identity")) {
            m_HaveSample=false;m_PoweredId=0;
            m_Status = m_Cars.Clear(m_SelectedId, ReleaseFleetRef)
                ? "Car identity released; fleet link, if any, remains." : "No live identity to release.";
        }
        if (ImGui::Button("Rename / change metadata plate")) {
            m_Status = m_Garage.Rename(m_SelectedId, m_Nickname, m_Plate)
                ? "Record nickname and plate updated (not native plate texture)." : "Invalid name or duplicate plate.";
        }
        ImGui::TextWrapped("Session fleet: explicitly link the selected record to CJ's current car and its recruited driver. Model match is required; the saved plate is metadata, not proof of identity.");
        if (ImGui::Button("Link current car and chauffeur to selected record")) {
            auto* player = FindPlayerPed();
            auto* car = FindPlayerVehicle(0, true);
            const livingworld::GarageVehicle* record = nullptr;
            for (const auto& candidate : m_Garage.Records())
                if (candidate.id == m_SelectedId) { record = &candidate; break; }
            m_Fleet.Prune(ReleaseFleetRef);
            if (player && player->IsAlive() && car && player->bInVehicle &&
                player->m_pVehicle == car &&
                livingworld::CanBeChauffeured(livingworld::ConvoyRuntime::Classify(car)) && car->m_pDriver &&
                car->m_pDriver != player && car->m_pDriver->IsAlive() &&
                player->GetPlayerGroup().GetMembership().IsFollower(car->m_pDriver) &&
                !CTheScripts::IsPlayerOnAMission() && player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN &&
                static_cast<int>(player->GetAreaCode()) == 0 &&
                static_cast<int>(car->GetAreaCode()) == 0 && !car->vehicleFlags.bEngineBroken &&
                car->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f) &&
                record && record->modelId == static_cast<int>(car->GetModelIndex()) &&
                BindSessionCar(car, record->id) &&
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
            const bool same = car && car == SelectedCar();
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
        ImGui::SliderInt("Grand Estate reserved bay (0 = none)", &m_EstateBay, 0,
            static_cast<int>(livingworld::GarageRegistry::EstateBayCount));
        if (ImGui::Button("Assign selected vehicle to estate bay")) {
            m_Status = m_Garage.AssignEstateBay(m_SelectedId, static_cast<unsigned>(m_EstateBay))
                ? "Bay reservation saved; this is not physical parking."
                : "Select a record and an unreserved bay.";
        }
        ImGui::TextDisabled("Grand Estate bay IDs match the 12-place 3D garage manifest; no GTA world anchor yet.");
        ImGui::InputInt("Virtual acquisition / resale price", &m_TradePrice);
        const auto* tradePlayer = FindPlayerPed();
        const auto* tradeRecord = m_Garage.Find(m_SelectedId);
        auto* tradeCar = SelectedCar();
        const auto& tradeBridge = livingworld::SharedChauffeurService();
        const auto& tradeOrder = livingworld::SharedHqConvoyOrder();
        const bool tradeSafe = tradePlayer && tradePlayer->IsAlive() && tradePlayer->bInVehicle &&
            tradeCar && tradePlayer->m_pVehicle == tradeCar && tradeRecord &&
            tradeRecord->modelId == static_cast<int>(tradeCar->GetModelIndex()) &&
            tradeCar->m_pDriver == tradePlayer && tradeCar->m_nNumPassengers == 0 &&
            tradeCar->m_nNumGettingIn == 0 && !tradeCar->IsMissionVehicle() &&
            tradeCar->GetStatus() != STATUS_WRECKED && tradeCar->GetHealth() > 250.f &&
            !tradeCar->m_pFire && !tradeCar->vehicleFlags.bIsLawEnforcer &&
            !tradeCar->vehicleFlags.bIsAmbulanceOnDuty && !tradeCar->vehicleFlags.bIsFireTruckOnDuty &&
            !tradeCar->vehicleFlags.bIsRCVehicle &&
            livingworld::ConvoyRuntime::Classify(tradeCar) == livingworld::VehicleClass::RoadCar &&
            tradeCar->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f) &&
            std::fabs(tradeCar->GetMoveSpeed().z) <= 0.02f &&
            tradePlayer->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission() &&
            !tradeBridge.convoyRegistered && !tradeBridge.service.Active() && !tradeBridge.directorBusy &&
            !tradeOrder.Pending() && !tradeOrder.Dispatched() && !m_Fleet.Find(m_SelectedId) &&
            m_TradePrice > 0;
        ImGui::BeginDisabled(!tradeSafe);
        if (ImGui::Button("Pay for selected record (virtual acquisition)")) {
            m_Status = m_Garage.RecordAcquisition(m_SelectedId, static_cast<std::uint64_t>(m_TradePrice),
                LivingWorldDirectorDebugModule::SpendVehicleBudget)
                ? "Acquisition paid from virtual estate treasury; existing car unchanged."
                : "Already acquired, invalid price, insufficient virtual funds or Director unavailable.";
        }
        if (ImGui::Button("Sell selected empty record (virtual resale)")) {
            if (m_Garage.RecordSale(m_SelectedId, static_cast<std::uint64_t>(m_TradePrice),
                    LivingWorldDirectorDebugModule::CreditVehicleBudget)) {
                m_Cars.Clear(m_SelectedId, ReleaseFleetRef);
                m_SelectedId = 0;
                m_Status = "Record sold; virtual treasury credited. Live GTA car remains unchanged.";
            } else m_Status = "Need paid record, empty trunk, resale <= acquisition and treasury capacity.";
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("Transactions are sandbox bookkeeping, not a dealership, theft detector or native money transfer.");
        RenderVehicleInteractions();
        RenderVehicleLife();
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Metadata is auto-saved by GTA Reversed DebugModules.json.");
    }
    ImGui::End();
}

namespace {
struct VehicleComponent {
    const char* label;
    eCarNodes node;
    eDoors door;
};
constexpr VehicleComponent Components[] = {
    {"Trunk", CAR_BOOT, DOOR_BOOT}, {"Hood", CAR_BONNET, DOOR_BONNET},
    {"Front left", CAR_DOOR_LF, DOOR_LEFT_FRONT}, {"Front right", CAR_DOOR_RF, DOOR_RIGHT_FRONT},
    {"Rear left", CAR_DOOR_LR, DOOR_LEFT_REAR}, {"Rear right", CAR_DOOR_RR, DOOR_RIGHT_REAR}
};

bool OrdinaryLock(CVehicle* car) {
    return car && (car->m_nDoorLock == CARLOCK_UNLOCKED ||
        car->m_nDoorLock == CARLOCK_NOT_USED || car->m_nDoorLock == CARLOCK_LOCKED);
}
bool Unlocked(CVehicle* car) {
    return car && (car->m_nDoorLock == CARLOCK_UNLOCKED || car->m_nDoorLock == CARLOCK_NOT_USED);
}

livingworld::VehicleAccessReading ReadAccess(CPlayerPed* player, CVehicle* car, const VehicleComponent& part) {
    livingworld::VehicleAccessReading reading{};
    // Cars only: helicopters/planes/quads also derive from CAutomobile.
    if (!player || !car || !car->IsAutomobile() ||
        livingworld::ConvoyRuntime::Classify(car) != livingworld::VehicleClass::RoadCar) return reading;
    auto* autoCar = static_cast<CAutomobile*>(car);
    const auto& transport = livingworld::SharedChauffeurService();
    const auto& order = livingworld::SharedHqConvoyOrder();
    reading.exactIdentity = true; // Caller resolves registered native reference.
    reading.safePlayer = player->IsAlive() && !player->bInVehicle &&
        player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission();
    // A car kept in the world by the Vehicle Workshop (cargo inside) is not script-owned.
    reading.safeCar = (!car->IsMissionVehicle() || LivingWorldVehicleDebugModule::IsKeptForCargo(car)) &&
        car->GetStatus() != STATUS_WRECKED &&
        !car->vehicleFlags.bIsDrowning && !car->vehicleFlags.bIsRCVehicle &&
        !car->vehicleFlags.bIsLawEnforcer && !car->vehicleFlags.bIsAmbulanceOnDuty &&
        !car->vehicleFlags.bIsFireTruckOnDuty && !car->m_pFire && car->GetHealth() > 250.f;
    reading.sameArea = player->GetAreaCode() == car->GetAreaCode();
    const auto speed = car->GetMoveSpeed();
    reading.stopped = speed.SquaredMagnitude2D() <= sq(0.02f) && std::fabs(speed.z) <= 0.02f;
    reading.empty = !car->m_pDriver && car->m_nNumPassengers == 0 && car->m_nNumGettingIn == 0;
    reading.transportIdle = !transport.convoyRegistered && !transport.service.Active() &&
        !transport.directorBusy && !order.Pending() && !order.Dispatched();
    reading.ordinaryLock = OrdinaryLock(car);
    reading.componentPresent = autoCar->IsComponentPresent(part.node);
    reading.componentIntact = reading.componentPresent && !autoCar->IsDoorMissing(part.door);
    if (reading.componentPresent) {
        CVector position{};
        autoCar->GetComponentWorldPosition(part.node, position);
        const auto delta = player->GetPosition() - position;
        reading.distanceSquared = delta.SquaredMagnitude2D();
        reading.heightDifference = delta.z;
    }
    return reading;
}
}

void LivingWorldGarageDebugModule::RenderVehicleInteractions() {
    auto* player = FindPlayerPed();
    auto* car = SelectedCar();
    const auto* record = m_Garage.Find(m_SelectedId);
    if (!record || !car || record->modelId != static_cast<int>(car->GetModelIndex())) car = nullptr;
    const char* labels[] = {"Trunk", "Hood", "Front left", "Front right", "Rear left", "Rear right"};
    ImGui::Combo("Vehicle component", &m_Component, labels, 6);
    const auto& part = Components[m_Component];
    const auto access = ReadAccess(player, car, part);
    const bool ready = livingworld::CanAccessVehicle(access);
    ImGui::TextWrapped("Physical controls: on foot, next to the selected part of the exact linked empty car, stopped and off mission/transport. Unlock first.");
    if (car) ImGui::Text("Observed health %.0f / 1000 | Engine %s | Lock %s", car->GetHealth(),
        car->vehicleFlags.bEngineBroken ? "broken" : "not broken", Unlocked(car) ? "unlocked" : "locked / restricted");
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button("Unlock normal vehicle lock")) {
        car->m_nDoorLock = CARLOCK_UNLOCKED;
        m_Status = "Native door lock unlocked.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Lock normal vehicle lock")) {
        car->m_nDoorLock = CARLOCK_LOCKED;
        m_Status = "Native door lock set (GTA may override).";
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!ready || !Unlocked(car));
    if (ImGui::Button("Open selected physical component")) {
        m_PoweredId=0;
        car->OpenDoor(player, part.node, part.door, 1.f, true);
        m_Status = "Native open request sent; observed angle determines cargo access.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Close selected physical component")) {
        m_PoweredId=0;
        car->OpenDoor(player, part.node, part.door, 0.f, true);
        m_Status = "Native close request sent.";
    }
    ImGui::SliderInt("Primary paint index", &m_PrimaryColor, 0, 63);
    ImGui::SliderInt("Secondary paint index", &m_SecondaryColor, 0, 63);
    if (ImGui::Button("Apply native paint colors")) {
        car->m_nPrimaryColor = static_cast<std::uint8_t>(m_PrimaryColor);
        car->m_nSecondaryColor = static_cast<std::uint8_t>(m_SecondaryColor);
        m_Status = "Live paint changed; not saved as physical vehicle state.";
    }
    if (ImGui::Button("Switch headlights on")) car->m_nOverrideLights = FORCE_CAR_LIGHTS_ON;
    ImGui::SameLine();
    if (ImGui::Button("Switch headlights off")) car->m_nOverrideLights = FORCE_CAR_LIGHTS_OFF;
    ImGui::SameLine();
    if (ImGui::Button("Restore automatic lights")) car->m_nOverrideLights = NO_CAR_LIGHT_OVERRIDE;
    if (ImGui::Button("Start engine (if functional)")) static_cast<CAutomobile*>(car)->SetEngineState(true);
    ImGui::SameLine();
    if (ImGui::Button("Stop engine")) static_cast<CAutomobile*>(car)->SetEngineState(false);
    if (car) ImGui::Text("Projectile protection: %s", car->physicalFlags.bBulletProof ? "on" : "off");
    if (ImGui::Button("Enable projectile protection (sandbox)")) {
        car->physicalFlags.bBulletProof = true;
        m_Status = "Native projectile-proof flag set; not full invulnerability or an armor model.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Disable projectile protection")) {
        car->physicalFlags.bBulletProof = false;
        m_Status = "Native projectile-proof flag cleared.";
    }
    ImGui::EndDisabled();
    const auto hood = ReadAccess(player, car, Components[1]);
    const bool serviceReady = livingworld::CanAccessCargo(hood, Unlocked(car),
        hood.componentIntact ? car->GetDooorAngleOpenRatio(DOOR_BONNET) : 0.f);
    ImGui::BeginDisabled(!serviceReady);
    if (ImGui::Button("Restore body and mechanical condition (sandbox)")) {
        // Fix resets body/wheel damage. Restrict to a non-burning, stopped,
        // ordinary, unoccupied automobile. No native cash is charged.
        auto* automobile = static_cast<CAutomobile*>(car);
        automobile->Fix();
        automobile->m_fHealth = 1000.f;
        automobile->vehicleFlags.bEngineBroken = false;
        m_Status = "Native repair requested; no fee charged. Verify model condition.";
    }
    ImGui::EndDisabled();

    const auto boot = ReadAccess(player, car, Components[0]);
    ImGui::BeginDisabled(!livingworld::CanAccessVehicle(boot)||!Unlocked(car));
    if(ImGui::Button("Power-open trunk")){
        m_PoweredId=m_SelectedId;m_PoweredOpen=true;
        m_PoweredStart=m_PoweredLast=static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    }
    ImGui::SameLine();
    if(ImGui::Button("Power-close trunk")){
        m_PoweredId=m_SelectedId;m_PoweredOpen=false;
        m_PoweredStart=m_PoweredLast=static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    }
    ImGui::EndDisabled();
    if(m_PoweredId&&ImGui::Button("Stop trunk motor"))m_PoweredId=0;
    ImGui::TextDisabled("Powered trunk: %s",m_PoweredId?"running":"idle");
    const float opening = boot.componentIntact ? car->GetDooorAngleOpenRatio(DOOR_BOOT) : 0.f;
    const bool cargoReady = !m_PoweredId && livingworld::CanAccessCargo(boot, Unlocked(car), opening);
    ImGui::Separator();
    ImGui::Text("Trunk access: %s", cargoReady ? "open and accessible" : "closed / unavailable");
    ImGui::TextWrapped("Virtual cargo only. No GTA cash, weapons, ammunition or world objects are created or removed.");
    ImGui::InputText("Cargo item", m_TrunkItem, sizeof(m_TrunkItem));
    ImGui::InputInt("Cargo quantity", &m_TrunkQuantity);
    const bool quantity = m_TrunkQuantity > 0 && m_TrunkQuantity <= livingworld::GarageRegistry::MaxTrunkQuantity;
    ImGui::BeginDisabled(!quantity);
    if (ImGui::Button("Provision virtual carried items (sandbox)")) {
        m_Status = m_Garage.ProvisionCarried(m_TrunkItem, static_cast<std::uint16_t>(m_TrunkQuantity))
            ? "Virtual inventory provisioned; no native inventory change." : "Invalid or full carried inventory.";
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!quantity || !cargoReady);
    if (ImGui::Button("Deposit carried items into trunk")) {
        m_Status = m_Garage.TransferCargo(m_SelectedId, m_TrunkItem, static_cast<std::uint16_t>(m_TrunkQuantity), true)
            ? "Virtual cargo transferred to trunk." : "Insufficient carried cargo or trunk capacity.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Withdraw trunk items")) {
        m_Status = m_Garage.TransferCargo(m_SelectedId, m_TrunkItem, static_cast<std::uint16_t>(m_TrunkQuantity), false)
            ? "Virtual cargo transferred to carried inventory." : "Insufficient trunk cargo or carried capacity.";
    }
    ImGui::EndDisabled();
    ImGui::Text("Carried virtual items:");
    for (const auto& item : m_Garage.CarriedItems())
        ImGui::BulletText("%s : %u", item.name.c_str(), static_cast<unsigned>(item.quantity));
    ImGui::Text("Selected trunk:");
    if (record) for (const auto& item : record->trunk)
        ImGui::BulletText("%s : %u", item.name.c_str(), static_cast<unsigned>(item.quantity));
}

void LivingWorldGarageDebugModule::UpdatePoweredTrunk() {
    if(!m_PoweredId)return;
    const auto now=static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    auto* player=FindPlayerPed();
    auto* car=SelectedCar();
    const auto* record=m_Garage.Find(m_PoweredId);
    if(m_GarageReadOnly||m_PoweredId!=m_SelectedId||!record||!car||
        record->modelId!=static_cast<int>(car->GetModelIndex())||
        !livingworld::CanAccessVehicle(ReadAccess(player,car,Components[0]))||!Unlocked(car)||
        now-m_PoweredStart>4000u){
        m_PoweredId=0;return;
    }
    const auto elapsed=now-m_PoweredLast;
    if(elapsed<100u)return;
    m_PoweredLast=now;
    const auto observed=car->GetDooorAngleOpenRatio(DOOR_BOOT);
    const auto next=livingworld::PoweredTrunkStep(observed,m_PoweredOpen,elapsed/1000.);
    if(next<0){m_PoweredId=0;return;}
    if((m_PoweredOpen&&observed>=.999f)||(!m_PoweredOpen&&observed<=.001f)){
        m_PoweredId=0;return;
    }
    car->OpenDoor(player,CAR_BOOT,DOOR_BOOT,static_cast<float>(next),true);
    if((m_PoweredOpen&&car->GetDooorAngleOpenRatio(DOOR_BOOT)>=.999f)||
        (!m_PoweredOpen&&car->GetDooorAngleOpenRatio(DOOR_BOOT)<=.001f))m_PoweredId=0;
}

namespace {
std::array<float,3> LifePosition(const CEntity* e) {
    const auto p=e->GetPosition(); return {p.x,p.y,p.z};
}
bool LifeCarSafe(CVehicle* car) {
    return car && car->IsAutomobile() && car->IsSubAutomobile() &&
        !car->IsMissionVehicle() && car->GetStatus()!=STATUS_WRECKED &&
        !car->m_pFire && !car->vehicleFlags.bIsDrowning &&
        !car->vehicleFlags.bIsRCVehicle && !car->vehicleFlags.bIsLawEnforcer &&
        !car->vehicleFlags.bIsAmbulanceOnDuty && !car->vehicleFlags.bIsFireTruckOnDuty &&
        car->GetHealth()>250.f;
}
bool LifeContextSafe(CPlayerPed* p) {
    const auto& bridge=livingworld::SharedChauffeurService();
    const auto& order=livingworld::SharedHqConvoyOrder();
    return p && p->IsAlive() && p->GetWantedLevel()==eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission() &&
        !bridge.convoyRegistered && !bridge.service.Active() && !bridge.directorBusy &&
        !order.Pending() && !order.Dispatched();
}
}

void LivingWorldGarageDebugModule::UpdateVehicleLife() {
    auto* player=FindPlayerPed();
    auto* car=FindPlayerVehicle(0,true);
    const auto id=m_Cars.IdOf(car);
    auto* condition=m_Garage.Condition(id);
    const auto* record=m_Garage.Find(id);
    if(m_GarageReadOnly||!m_TrackDriving||!LifeContextSafe(player)||!LifeCarSafe(car)||
        !player->bInVehicle||player->m_pVehicle!=car||car->m_pDriver!=player||
        !condition||!record||record->modelId!=static_cast<int>(car->GetModelIndex())||
        player->GetAreaCode()!=car->GetAreaCode()) {
        m_HaveSample=false;m_LastSpeed=0;return;
    }
    const auto now=static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    const auto pos=LifePosition(car);
    const auto area=static_cast<int>(car->GetAreaCode());
    if(!m_HaveSample||m_SampleId!=id||m_SampleArea!=area) {
        m_HaveSample=true;m_SampleId=id;m_SampleArea=area;m_SampleTime=now;m_SamplePosition=pos;
        m_LastSpeed=0;return;
    }
    const auto elapsed=now-m_SampleTime;
    if(elapsed<250u)return;
    const auto dx=static_cast<double>(pos[0])-m_SamplePosition[0];
    const auto dy=static_cast<double>(pos[1])-m_SamplePosition[1];
    const auto dz=static_cast<double>(pos[2])-m_SamplePosition[2];
    const auto distance=std::sqrt(dx*dx+dy*dy+dz*dz);
    m_SampleTime=now;m_SamplePosition=pos;
    auto* automobile=static_cast<CAutomobile*>(car);
    livingworld::DrivingSample sample{elapsed/1000.,distance,
        std::clamp(std::fabs(static_cast<double>(car->m_GasPedal)),0.,1.),
        std::clamp(std::fabs(static_cast<double>(car->m_BrakePedal)),0.,1.),
        std::clamp(std::fabs(static_cast<double>(car->m_fSteerAngle)),0.,1.),
        static_cast<bool>(car->vehicleFlags.bEngineOn),{}};
    for(std::size_t i=0;i<4;i++) sample.slipping[i]=
        automobile->m_WheelStates[i]==WHEEL_STATE_SPINNING||
        automobile->m_WheelStates[i]==WHEEL_STATE_SKIDDING;
    if(livingworld::SimulateDrive(*condition,sample)){
        m_LastSpeed=distance/sample.seconds*3.6;
        // Opt-in native effect only for the exact CJ-driven car in safe free roam.
        // Never set engine-broken, force a restart, or change global handling.
        if(m_FuelCutoff&&condition->fuel<=0) automobile->SetEngineState(false);
        // Use the damage manager's wheel status (native wheel physics reads it).
        // Avoid BurstTyre(), which also increments a vanilla gunfire statistic.
        if(m_TyreFailure&&!car->vehicleFlags.bTyresDontBurst)
            for(unsigned i=0;i<4;i++){
                const auto wheel=static_cast<eCarWheel>(i);
                if(condition->tyres[i]<=0&&automobile->GetDamageManager().GetWheelStatus(wheel)==WHEEL_STATUS_OK)
                    automobile->GetDamageManager().SetWheelStatus(wheel,WHEEL_STATUS_BURST);
            }
    }else m_LastSpeed=0;
}

void LivingWorldGarageDebugModule::RenderVehicleLife() {
    using namespace livingworld;
    if(!ImGui::CollapsingHeader("Fuel, driving telemetry and workshop"))return;
    if(ImGui::Checkbox("Track registered CJ-driven cars (opt-in)",&m_TrackDriving)){
        m_HaveSample=false;m_LastSpeed=0;
    }
    ImGui::Checkbox("Experimental native engine cutoff at empty tank",&m_FuelCutoff);
    ImGui::Checkbox("Experimental native tyre failure at zero tread",&m_TyreFailure);
    ImGui::TextWrapped("Tracking pauses during missions, transport, wanted level, invalid samples and non-CJ driving. Wear and temperatures are virtual, not global handling changes.");
    auto* player=FindPlayerPed();
    auto* car=SelectedCar();
    auto* condition=m_Garage.Condition(m_SelectedId);
    if(condition){
        ImGui::Text("Fuel %.2f / %.0f L | Odometer %.3f km",condition->fuel,VehicleCondition::Tank,condition->kilometres);
        ImGui::ProgressBar(static_cast<float>(condition->fuel/VehicleCondition::Tank));
        ImGui::Text("Oil %.1f%% | Brakes %.1f%% | Engine %.1f C | Brakes %.1f C",
            condition->oil,condition->brakes,condition->engineTemperature,condition->brakeTemperature);
        const char* wheelNames[]={"Front left","Rear left","Front right","Rear right"};
        for(std::size_t i=0;i<4;i++) ImGui::Text("%s: tread %.1f%%",wheelNames[i],condition->tyres[i]);
        if(condition->fuel<5) ImGui::TextDisabled("LOW FUEL");
        if(condition->oil<20||condition->brakes<20||*std::min_element(condition->tyres.begin(),condition->tyres.end())<20)
            ImGui::TextDisabled("SERVICE DUE");
        if(condition->engineTemperature>105||condition->brakeTemperature>350)ImGui::TextDisabled("HIGH SIMULATED TEMPERATURE");
    }
    if(car&&LifeCarSafe(car)){
        const auto* a=static_cast<CAutomobile*>(car);
        ImGui::Text("Observed gear %u | native dirt %.1f | throttle %.2f | brake %.2f",
            static_cast<unsigned>(car->m_nCurrentGear),car->m_fDirtLevel,car->m_GasPedal,car->m_BrakePedal);
        if(m_HaveSample&&m_SampleId==m_SelectedId)ImGui::Text("Sampled speed %.1f km/h",m_LastSpeed);
        for(std::size_t i=0;i<4;i++)ImGui::TextDisabled("Wheel %zu: suspension %.2f | state %d",
            i,a->m_fWheelsSuspensionCompression[i],static_cast<int>(a->m_WheelStates[i]));
    }
    const char* names[]={"Fuel pump","Workshop","Car wash"};
    ImGui::Combo("Service point type",&m_ServiceLocationType,names,3);
    auto& point=m_ServiceLocations[static_cast<std::size_t>(m_ServiceLocationType)];
    if(ImGui::Button("Mark service point at CJ")){
        if(LifeContextSafe(player)&&!player->bInVehicle){
            ServiceLocation candidate{true,LifePosition(player),static_cast<int>(player->GetAreaCode())};
            if(candidate.Valid()){point=candidate;m_Status="Service point recorded (logical, no new building).";}
        }
    }
    ImGui::SameLine();
    if(ImGui::Button("Clear selected service point"))point={};
    for(std::size_t i=0;i<m_ServiceLocations.size();i++){
        const auto& p=m_ServiceLocations[i];
        ImGui::TextDisabled("%s: %s (%.1f, %.1f, %.1f / area %d)",names[i],
            p.marked?"marked":"unset",p.point[0],p.point[1],p.point[2],p.area);
    }
    const auto* record=m_Garage.Find(m_SelectedId);
    const bool ready=condition&&record&&LifeContextSafe(player)&&LifeCarSafe(car)&&
        record->modelId==static_cast<int>(car->GetModelIndex())&&!player->bInVehicle&&
        player->GetAreaCode()==car->GetAreaCode()&&
        !car->m_pDriver&&!car->m_nNumPassengers&&!car->m_nNumGettingIn&&!car->vehicleFlags.bEngineOn&&
        car->GetMoveSpeed().SquaredMagnitude2D()<=sq(0.02f)&&std::fabs(car->GetMoveSpeed().z)<=.02f&&
        (player->GetPosition()-car->GetPosition()).SquaredMagnitude2D()<=sq(5.f)&&
        std::fabs(player->GetPosition().z-car->GetPosition().z)<=2.f;
    const char* services[]={"Fill tank","Replace all tyres","Change oil","Replace brakes","Wash body"};
    const unsigned locations[]={0,1,1,1,2};
    for(unsigned i=0;i<5;i++){
        const auto kind=static_cast<VehicleService>(i);
        const auto q=condition?QuoteService(*condition,kind):ServiceQuote{};
        const auto& location=m_ServiceLocations[locations[i]];
        const bool atPoint=ready&&location.Near(LifePosition(car),static_cast<int>(car->GetAreaCode()))&&
            location.Near(LifePosition(player),static_cast<int>(player->GetAreaCode()));
        ImGui::PushID(static_cast<int>(i));
        ImGui::BeginDisabled(!atPoint||!q.price);
        if(ImGui::Button(services[i])){
            if(PayVehicleService(*condition,kind,LivingWorldDirectorDebugModule::SpendVehicleBudget)){
                if(kind==VehicleService::Tyres){
                    auto* a=static_cast<CAutomobile*>(car);
                    for(unsigned wheel=0;wheel<4;wheel++)a->FixTyre(static_cast<eWheels>(wheel));
                }
                if(kind==VehicleService::Wash)car->m_fDirtLevel=0.f;
                m_Status="Workshop service paid from virtual treasury.";
            }else m_Status="Service refused: funds or Director unavailable.";
        }
        ImGui::EndDisabled();
        ImGui::SameLine();ImGui::Text("$%llu virtual",static_cast<unsigned long long>(q.price));
        ImGui::PopID();
    }
    ImGui::TextWrapped("Services require CJ and the exact empty car near a marked service point, engine off. Native tyre repair and dirt cleaning are requested; oil/brake/fuel records are simulated.");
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
            {"parked", record.parkedAtSavedSpot},
            {"estateBay", record.estateBay}, {"acquisitionCost", record.acquisitionCost},
            {"condition", {{"fuel",record.condition.fuel},{"km",record.condition.kilometres},
                {"oil",record.condition.oil},{"brakes",record.condition.brakes},
                {"engineTemp",record.condition.engineTemperature},{"brakeTemp",record.condition.brakeTemperature},
                {"tyres",record.condition.tyres}}}
        });
    }
    json carried = json::array();
    for (const auto& item : m_Garage.CarriedItems())
        carried.push_back({{"name", item.name}, {"quantity", item.quantity}});
    json locations=json::array();
    for(const auto& p:m_ServiceLocations)locations.push_back({{"marked",p.marked},{"point",p.point},{"area",p.area}});
    return json{{"open", m_IsOpen}, {"nextId", m_Garage.NextId()},
                {"vehicles", std::move(records)}, {"carried", std::move(carried)}, {"serviceLocations",locations}};
}

void LivingWorldGarageDebugModule::Deserialize(const json& state) {
    ClearCrewPreview();
    m_FacilitySandbox = livingworld::FacilitySandbox{}; // Explicitly session-only.
    m_Cars.ClearAll(ReleaseFleetRef);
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
    std::vector<livingworld::TrunkItem> carried;
    std::array<livingworld::ServiceLocation,3> locations{};
    m_TrackDriving=false;m_FuelCutoff=false;m_TyreFailure=false;m_HaveSample=false;m_LastSpeed=0;m_PoweredId=0;
    std::uint32_t nextId = 0; // 0 is only used for legacy saves without nextId.
    try {
        if(const auto it=state.find("serviceLocations");it!=state.end()){
            if(!it->is_array()||it->size()!=locations.size()){reject();return;}
            for(std::size_t i=0;i<locations.size();i++){
                const auto& v=it->at(i);const auto& a=v.at("area");
                if(!v.at("marked").is_boolean()||!a.is_number_integer()||
                    (a.is_number_unsigned()&&a.get<std::uint64_t>()>255)){reject();return;}
                auto area=a.get<std::int64_t>();if(area<0||area>255){reject();return;}
                locations[i]={v.at("marked").get<bool>(),v.at("point").get<std::array<float,3>>(),static_cast<int>(area)};
                if(!locations[i].Valid()){reject();return;}
            }
        }
        if (const auto it = state.find("carried"); it != state.end()) {
            if (!it->is_array() || it->size() > livingworld::GarageRegistry::MaxCarriedTypes) {
                reject(); return;
            }
            for (const auto& item : *it) {
                const auto& q = item.at("quantity");
                if (!q.is_number_integer() ||
                    (q.is_number_unsigned() && q.get<std::uint64_t>() > livingworld::GarageRegistry::MaxTrunkQuantity)) {
                    reject(); return;
                }
                const auto amount = q.get<std::int64_t>();
                if (amount <= 0 || amount > livingworld::GarageRegistry::MaxTrunkQuantity) {
                    reject(); return;
                }
                carried.push_back({item.at("name").get<std::string>(), static_cast<std::uint16_t>(amount)});
            }
        }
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
                if(const auto value=data.find("condition");value!=data.end()){
                    const auto& v=*value;
                    auto& q=records.back().condition;
                    q={v.at("fuel").get<double>(),v.at("km").get<double>(),v.at("oil").get<double>(),
                        v.at("brakes").get<double>(),v.at("engineTemp").get<double>(),v.at("brakeTemp").get<double>(),
                        v.at("tyres").get<std::array<double,4>>()};
                    if(!q.Valid()){reject();return;}
                }
                if (const auto bay = data.find("estateBay"); bay != data.end()) {
                    if (!bay->is_number_integer() ||
                        (bay->is_number_unsigned() && bay->get<std::uint64_t>() > livingworld::GarageRegistry::EstateBayCount)) {
                        reject(); return;
                    }
                    const auto value = bay->get<std::int64_t>();
                    if (value < 0 || value > livingworld::GarageRegistry::EstateBayCount) { reject(); return; }
                    records.back().estateBay = static_cast<std::uint8_t>(value);
                }
                if (const auto cost = data.find("acquisitionCost"); cost != data.end()) {
                    if (!cost->is_number_integer() ||
                        (cost->is_number_unsigned() && cost->get<std::uint64_t>() > livingworld::GarageRegistry::MaxAcquisitionCost)) {
                        reject(); return;
                    }
                    const auto value = cost->get<std::int64_t>();
                    if (value < 0 || static_cast<std::uint64_t>(value) > livingworld::GarageRegistry::MaxAcquisitionCost) {
                        reject(); return;
                    }
                    records.back().acquisitionCost = static_cast<std::uint64_t>(value);
                }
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
    if (!m_Garage.Restore(std::move(records), nextId, std::move(carried))) {
        reject();
        return;
    }
    m_ServiceLocations=locations;
    m_GarageReadOnly = false;
    m_UnreadableGarageState = json{};
    m_Status = "Garage data validated and loaded.";
}
