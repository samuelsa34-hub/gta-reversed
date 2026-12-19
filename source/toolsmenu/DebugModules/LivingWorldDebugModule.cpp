#include "StdInc.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"

#include "LivingWorldDebugModule.h"
#include "LivingWorldGarageDebugModule.h"
#include "extensions/LivingWorld/ChauffeurBoarding.h"
#include "extensions/LivingWorld/ChauffeurAssignment.h"
#include "extensions/LivingWorld/HqConvoyOrder.h"
#include "extensions/LivingWorld/ConvoyRuntime.h"
#include "PlayerPed.h"
#include "Pools/Pools.h"
#include "Pools/VehiclePool.h"
#include "Radar.h"

#include <imgui.h>
#include <cmath>

namespace {

CVehicle* FindClosestDrivenCar(const livingworld::ConvoyManager& convoy) {
    const auto* player = FindPlayerPed();
    auto* pool = GetVehiclePool();
    if (!player || !pool) {
        return nullptr;
    }
    CVehicle* closest = nullptr;
    float bestDistSq = 40.f * 40.f;
    for (auto& vehicle : pool->GetAllValid()) {
        if (!livingworld::CanEscort(livingworld::ConvoyRuntime::Classify(&vehicle))
            || !vehicle.m_pDriver || vehicle.m_pDriver == player
            || vehicle.vehicleFlags.bEngineBroken || convoy.Contains(&vehicle)
            || !livingworld::EscortHeightAcceptable(vehicle.GetPosition().z, player->GetPosition().z)) {
            continue;
        }
        const float distSq = (vehicle.GetPosition() - player->GetPosition()).SquaredMagnitude2D();
        if (distSq < bestDistSq) {
            closest = &vehicle;
            bestDistSq = distSq;
        }
    }
    return closest;
}

struct ChauffeurCandidate {
    CVehicle* car{};
    CPed* driver{};
};

ChauffeurCandidate FindChauffeurCandidate(CPlayerPed* player) {
    if (!player || player->bInVehicle || CTheScripts::IsPlayerOnAMission()) {
        return {};
    }
    auto* pool = GetVehiclePool();
    if (!pool) {
        return {};
    }
    ChauffeurCandidate candidate{};
    float bestDistance = 30.f * 30.f;
    for (auto& car : pool->GetAllValid()) {
        if (!livingworld::CanBeChauffeured(livingworld::ConvoyRuntime::Classify(&car))
            || car.m_pDriver || car.m_nNumPassengers != 0 || car.m_nNumGettingIn != 0
            || car.vehicleFlags.bEngineBroken || car.GetMoveSpeed().SquaredMagnitude2D() > sq(0.02f)
            || (car.GetPosition() - player->GetPosition()).SquaredMagnitude2D() > sq(25.f)) {
            continue;
        }
        for (auto* const member : player->GetPlayerGroup().GetMembership().GetFollowers()) {
            if (!member || !member->IsAlive() || member->bInVehicle) {
                continue;
            }
            const float distSq = (member->GetPosition() - car.GetPosition()).SquaredMagnitude2D();
            if (distSq < bestDistance) {
                candidate = {&car, member};
                bestDistance = distSq;
            }
        }
    }
    return candidate;
}

bool ReadPlayerWaypoint(float (&target)[3]) {
    for (const auto& trace : CRadar::ms_RadarTrace) {
        if (trace.m_bTrackingBlip && trace.m_nBlipSprite == RADAR_SPRITE_WAYPOINT) {
            target[0] = trace.m_vPosition.x;
            target[1] = trace.m_vPosition.y;
            target[2] = trace.m_vPosition.z;
            return true;
        }
    }
    return false;
}

livingworld::ServicePoint ServicePosition(const CEntity* entity) {
    if (!entity) return {};
    const auto p = entity->GetPosition();
    return {p.x, p.y, p.z};
}

bool ServicePlayerSafe(const CPlayerPed* player) {
    return player && player->IsAlive() && !player->bInVehicle &&
        static_cast<int>(player->GetAreaCode()) == 0 &&
        player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission();
}

bool ServiceCarReady(CVehicle* car, CPlayerPed* player) {
    return car && player && livingworld::CanBeChauffeured(livingworld::ConvoyRuntime::Classify(car)) &&
        static_cast<int>(car->GetAreaCode()) == 0 &&
        car->m_pDriver && car->m_pDriver != player && car->m_pDriver->IsAlive() &&
        player->GetPlayerGroup().GetMembership().IsFollower(car->m_pDriver) &&
        !car->vehicleFlags.bEngineBroken && car->m_nNumPassengers == 0 &&
        car->m_nNumGettingIn == 0 && car->m_nMaxPassengers > 0;
}

} // namespace

bool LivingWorldDebugModule::SelectedFleetReady(CVehicle* car) const {
    if (!m_FleetRecordId) return true; // Manual registration path.
    const auto* fleet = LivingWorldGarageDebugModule::GetFleet();
    const auto* binding = fleet ? fleet->Find(m_FleetRecordId) : nullptr;
    return binding && car && binding->car == car && binding->driver &&
        car->m_pDriver == binding->driver;
}

bool LivingWorldDebugModule::StartChauffeurService(
    livingworld::ServiceKind kind, livingworld::ServicePoint target
) {
    using namespace livingworld;
    auto& bridge = SharedChauffeurService();
    auto& order = SharedHqConvoyOrder();
    auto* player = FindPlayerPed();
    auto* car = m_Convoy.GetLeader();
    const bool safe = !bridge.directorBusy && !order.Dispatched() &&
        !(kind == ServiceKind::GarageReturn && order.Pending()) &&
        !m_Convoy.IsMoving() && m_Convoy.GetTripState() != TripState::EnRoute &&
        m_Convoy.GetVehicleCount() == 1 && ServicePlayerSafe(player) &&
        ServiceCarReady(car, player) && SelectedFleetReady(car);
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    if (!bridge.service.Start(kind, target, ServicePosition(car), ServicePosition(player), now, safe))
        return false;
    if (!m_Convoy.DriveToWaypoint(CVector{target.x, target.y, target.z}, 20)) {
        bridge.service.Cancel();
        m_Convoy.Hold();
        return false;
    }
    return true;
}

void LivingWorldDebugModule::UpdateChauffeurService(std::uint32_t now) {
    using namespace livingworld;
    auto& bridge = SharedChauffeurService();
    auto& service = bridge.service;
    auto* player = FindPlayerPed();
    auto* car = m_Convoy.GetLeader();
    const bool safe = !bridge.directorBusy && !SharedHqConvoyOrder().Dispatched() &&
        m_Convoy.GetVehicleCount() == 1 && ServicePlayerSafe(player) &&
        ServiceCarReady(car, player) && SelectedFleetReady(car);
    const bool parked = car && car->GetMoveSpeed().SquaredMagnitude2D() <= sq(0.02f) &&
        std::fabs(car->GetMoveSpeed().z) <= 0.02f;
    const auto action = service.Observe(now, safe, m_Convoy.IsMoving(), parked,
        ServicePosition(car), ServicePosition(player));
    switch (action) {
    case ServiceAction::None: break;
    case ServiceAction::Hold:
        m_Status = service.AcknowledgeHold(m_Convoy.Hold())
            ? "Chauffeur reached the marked point; waiting for actual stop."
            : "Chauffeur hold failed; service interrupted.";
        break;
    case ServiceAction::ConfirmStopped:
        if (service.AcknowledgeStopped(m_Convoy.MarkStoppedServiceArrival()))
            m_Status = service.Kind() == ServiceKind::Pickup
                ? "Chauffeur stopped at pickup. Ask CJ to board when ready."
                : "Chauffeur stopped near marked garage point.";
        else m_Status = "Service stop could not be confirmed.";
        break;
    case ServiceAction::Abort:
        m_Convoy.Hold();
        m_Status = "Chauffeur service interrupted or timed out; hold requested.";
        break;
    }
}

void LivingWorldDebugModule::RenderChauffeurService() {
    using namespace livingworld;
    auto& service = SharedChauffeurService().service;
    auto* player = FindPlayerPed();
    ImGui::Separator();
    ImGui::Text("Personal chauffeur: %s", ServiceStateLabel(service.State()));
    if (m_FleetRecordId) ImGui::Text("Selected fleet record #%u", m_FleetRecordId);
    if (service.State() != ServiceState::Idle) {
        const auto target = service.Target();
        ImGui::Text("%s: %.1f, %.1f, %.1f",
            service.Kind() == ServiceKind::Pickup ? "Pickup" : "Return",
            target.x, target.y, target.z);
    }
    if (m_HasGaragePoint)
        ImGui::Text("Garage marker: %.1f, %.1f, %.1f", m_GaragePoint.x, m_GaragePoint.y, m_GaragePoint.z);
    if (!service.Active()) {
        if (ImGui::Button("Select closest available garage chauffeur")) {
            const auto* fleet = LivingWorldGarageDebugModule::GetFleet();
            const auto& order = SharedHqConvoyOrder();
            if (!fleet || !ServicePlayerSafe(player) || SharedChauffeurService().directorBusy ||
                order.Dispatched() || m_Convoy.GetVehicleCount() || m_Convoy.IsMoving()) {
                m_Status = "Need a safe on-foot CJ and an empty idle convoy; finish other activities first.";
            } else {
                const auto p = ServicePosition(player);
                const auto* selected = fleet->Choose([&](const auto& e) -> float {
                    auto* car = e.car;
                    if (!ServiceCarReady(car, player) || car->m_pDriver != e.driver ||
                        car->GetMoveSpeed().SquaredMagnitude2D() > sq(0.02f) ||
                        std::fabs(car->GetMoveSpeed().z) > 0.02f ||
                        !ServiceNear(ServicePosition(car), p, 300.f, 25.f)) return -1.f;
                    return (car->GetPosition() - player->GetPosition()).SquaredMagnitude2D();
                }, 300.f);
                if (selected && m_Convoy.AddVehicle(selected->car)) {
                    m_FleetRecordId = selected->id;
                    m_Status = "Fleet record #" + std::to_string(selected->id) +
                        " selected. Call chauffeur, then board when stopped.";
                } else m_Status = "No linked, stopped, empty car with its assigned recruited chauffeur within 300m.";
            }
        }
        if (ImGui::Button("Call chauffeur to CJ's roadside position")) {
            m_Status = StartChauffeurService(ServiceKind::Pickup, ServicePosition(player))
                ? "Pickup requested. Wait within 6m of the marked point."
                : "Need one registered car, recruited driver, safe exterior and distance <=300m.";
        }
        if (ImGui::Button("Mark garage return point at CJ")) {
            if (ServicePlayerSafe(player)) {
                m_GaragePoint = ServicePosition(player);
                m_HasGaragePoint = true;
                m_Status = "Garage return point marked for this session; choose a reachable road.";
            } else m_Status = "Mark a reachable exterior point on foot.";
        }
        if (ImGui::Button("Send chauffeur back to garage marker")) {
            m_Status = m_HasGaragePoint && StartChauffeurService(ServiceKind::GarageReturn, m_GaragePoint)
                ? "Garage return requested; no passenger aboard."
                : "Mark a garage point, exit near the car, clear pending HQ order; range <=300m.";
        }
    }
    if (service.Active() && ImGui::Button("Cancel chauffeur service")) {
        m_Convoy.Hold();
        service.Cancel();
        m_Status = "Chauffeur service cancelled; hold requested.";
    }
    ImGui::TextWrapped("One registered exterior car, recruited driver, no passengers, local 300m range. Pick a reachable roadside position; no automatic path validation.");
}

void LivingWorldDebugModule::PublishConvoyActivity() {
    livingworld::SharedChauffeurService().PublishConvoyState(
        m_Convoy.GetVehicleCount() != 0,
        m_Convoy.IsMoving() || m_Convoy.GetTripState() == livingworld::TripState::EnRoute);
}

void LivingWorldDebugModule::Simulate() {
    PublishConvoyActivity();
    // Pre-render debug updates run even when F7 menu is hidden.
    // Drop destroyed vehicles first; promotes a new leader if needed.
    auto& order = livingworld::SharedHqConvoyOrder();
    order.Tick(static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
    // LW-023: an original mission must never meet Living World driving orders. Every
    // convoy vehicle is handed back to the game (original owner and speed restored).
    if (CTheScripts::IsPlayerOnAMission()) {
        if (m_Convoy.GetVehicleCount() != 0) {
            auto& bridge = livingworld::SharedChauffeurService();
            if (bridge.service.Active()) bridge.service.Cancel();
            if (order.Dispatched()) order.Finish(false);
            m_Convoy.Clear();
            PublishConvoyActivity();
            m_Status = "An original mission started: convoy vehicles were handed back to the game.";
        }
        return;
    }
    if (livingworld::SharedChauffeurService().service.Active()) {
        UpdateChauffeurService(static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
        return;
    }
    if (order.Dispatched()) {
        const auto* cj = FindPlayerPed();
        const auto* car = m_Convoy.GetLeader();
        if (!cj || !cj->IsAlive() || CTheScripts::IsPlayerOnAMission() ||
            cj->GetWantedLevel() != eWantedLevel::WANTED_CLEAN || !car || !cj->bInVehicle || cj->m_pVehicle != car ||
            !car->m_pDriver || car->m_pDriver == cj || !car->m_pDriver->IsAlive()) {
            m_Convoy.Hold();
            order.Finish(false);
            m_Status = "HQ trip interrupted: passenger, chauffeur or safe context lost.";
            return;
        }
    }
    m_Convoy.Update();
    if (m_Convoy.GetTripState() != livingworld::TripState::EnRoute) {
        if (order.Dispatched()) order.Finish(false);
        return;
    }
    const auto* leader = m_Convoy.GetLeader();
    const auto* player = FindPlayerPed();
    const bool cjSeated = leader && player && player->bInVehicle
        && player->m_pVehicle == leader && leader->m_pDriver != player;
    const bool driverReady = leader && leader->m_pDriver && leader->m_pDriver != player
        && leader->m_pDriver->IsAlive();
    switch (m_Convoy.UpdateTrip(cjSeated, driverReady)) {
    case livingworld::TripState::Arrived:
        order.Finish(true);
        m_Status = "Destination reached; convoy hold requested.";
        break;
    case livingworld::TripState::Interrupted:
        order.Finish(false);
        m_Status = "Trip interrupted: CJ left the car or chauffeur unavailable.";
        break;
    default: break;
    }
    if (m_Convoy.GetTripState() == livingworld::TripState::EnRoute) {
        m_Convoy.RecoverEscorts(CTimer::GetTimeInMS());
    }
}

void LivingWorldDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Convoy", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldDebugModule::RenderWindow() {
    if (!m_IsOpen) {
        return;
    }
    if (livingworld::runtime::RenderBlockedWindow("Living World - Convoy (experimental)", &m_IsOpen)) return;
    ImGui::SetNextWindowSize({440.f, 335.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Convoy (experimental)", &m_IsOpen)) {
        ImGui::TextUnformatted("Existing NPC-driven cars only; no vehicle spawning.");
        ImGui::Text("Vehicles: %zu / %zu", m_Convoy.GetVehicleCount(), livingworld::ConvoyManager::MaxVehicles);
        ImGui::Text("Trip: %s", livingworld::TripStateLabel(m_Convoy.GetTripState()));
        ImGui::Text("Automatic escort recovery commands: %zu", m_Convoy.GetAutoRecoveryCount());
        const auto coverage = m_Convoy.GetSecurityReport();
        ImGui::Text("Escort coverage: %zu near / %zu distant / %zu unavailable", coverage.close, coverage.distant, coverage.missing);
        if (coverage.total && !coverage.HasCoverage()) ImGui::TextDisabled("No escort within 75m: perimeter uncovered.");
        auto& service = livingworld::SharedChauffeurService().service;
        if (!service.Active()) {
            if (ImGui::Button("Assign group follower as chauffeur (empty car)")) {
                if (m_Convoy.GetVehicleCount() != 0) {
                    m_Status = "Clear the existing convoy first.";
                } else if (auto* player = FindPlayerPed()) {
                    const auto [car, follower] = FindChauffeurCandidate(player);
                    if (car && follower && livingworld::RequestFollowerAsDriver(car, follower, player)) {
                        if (m_Convoy.AddVehicle(car)) m_FleetRecordId = 0;
                        m_Status = "Follower asked to enter as driver. Allow him to board before ordering CJ to enter.";
                    } else {
                        m_Status = "Requires a recruited follower near an empty parked car (within 25m of CJ).";
                    }
                } else {
                    m_Status = "Player unavailable.";
                }
            }
            if (ImGui::Button("Register CJ's current car")) {
                auto* vehicle = FindPlayerVehicle(0, true);
                auto* player = FindPlayerPed();
                const auto kind = livingworld::ConvoyRuntime::Classify(vehicle);
                if (!vehicle || !vehicle->m_pDriver || vehicle->m_pDriver == player) {
                    m_Status = "CJ must be a passenger with an NPC driver.";
                } else if (m_Convoy.GetVehicleCount() == 0 ? !livingworld::CanLeadConvoy(kind)
                                                           : !livingworld::CanEscort(kind)) {
                    m_Status = livingworld::VehicleRoleRefusal(kind);
                } else {
                    const bool first = m_Convoy.GetVehicleCount() == 0;
                    const bool added = m_Convoy.AddVehicle(vehicle);
                    if (first && added) m_FleetRecordId = 0;
                    m_Status = added ? "Vehicle added." : "Vehicle cannot be registered.";
                }
            }
            if (ImGui::Button("Register nearby NPC-driven car (40m)")) {
                if (auto* vehicle = FindClosestDrivenCar(m_Convoy)) {
                    const bool first = m_Convoy.GetVehicleCount() == 0;
                    const bool added = m_Convoy.AddVehicle(vehicle);
                    if (first && added) m_FleetRecordId = 0;
                    m_Status = added ? "Vehicle added." : "Vehicle cannot be registered.";
                } else {
                    m_Status = "No eligible nearby NPC vehicle found.";
                }
            }
            if (ImGui::Button("Ask CJ to board leader as passenger")) {
                m_Status = livingworld::RequestPlayerBoardAsPassenger(m_Convoy.GetLeader(), FindPlayerPed())
                    ? "Boarding task requested; allow CJ to enter before dispatch."
                    : "Cannot board: register a parked NPC-driven car with a free passenger seat nearby.";
            }
        }
        RenderChauffeurService();
        ImGui::Separator();
        ImGui::InputFloat3("Destination XYZ", m_Destination);
        if (ImGui::Button("Use map waypoint")) {
            m_Status = ReadPlayerWaypoint(m_Destination)
                ? "Waypoint selected. Dispatch when ready."
                : "Set a waypoint on the game map first.";
        }
        ImGui::SliderInt("Cruise speed", &m_CruiseSpeed, 8, 90);
        // Do not dispatch a new chauffeur before he has taken the wheel
        // and CJ has actually completed his passenger-entry task.
        const auto* leader = m_Convoy.GetLeader();
        const auto* player = FindPlayerPed();
        const bool driverReady = leader && leader->m_pDriver && leader->m_pDriver != player
            && leader->m_pDriver->IsAlive();
        const bool cjReady = player && player->bInVehicle && player->m_pVehicle == leader
            && leader && leader->m_pDriver != player;
        ImGui::Text("Chauffeur at wheel: %s | CJ seated: %s",
            driverReady ? "yes" : "no", cjReady ? "yes" : "no");
        auto& order = livingworld::SharedHqConvoyOrder();
        const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
        order.Tick(now);
        ImGui::Text("HQ order: %s", livingworld::HqConvoyOrderLabel(order.State()));
        if (order.Pending()) {
            const auto dest = order.Destination();
            ImGui::Text("HQ destination %.1f, %.1f, %.1f | speed %u",
                dest.x, dest.y, dest.z, static_cast<unsigned>(order.Speed()));
            if (ImGui::Button("Confirm HQ order and dispatch")) {
                const bool ready = !service.Active() && driverReady && cjReady && player && player->IsAlive() &&
                    player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission() &&
                    !m_Convoy.IsMoving();
                if (order.CanDispatch(now, ready) && m_Convoy.DriveToWaypoint(
                    CVector{dest.x, dest.y, dest.z}, order.Speed())) {
                    order.MarkDispatched(now, true);
                    m_Status = "HQ transport dispatched.";
                } else m_Status = "HQ dispatch refused: wait for a ready chauffeur, passenger and idle convoy.";
            }
            if (ImGui::Button("Cancel pending HQ order")) order.Cancel();
        }
        if (ImGui::Button("Dispatch")) {
            if (service.Active()) {
                m_Status = "Finish or cancel chauffeur service before dispatch.";
            } else if (order.Pending() || order.Dispatched()) {
                m_Status = "Confirm or cancel the pending HQ order; do not overwrite an active HQ trip.";
            } else if (!driverReady || !cjReady) {
                m_Status = "Wait for NPC chauffeur to drive and CJ to sit as passenger.";
            } else {
                m_Status = m_Convoy.DriveToWaypoint(
                    CVector{m_Destination[0], m_Destination[1], m_Destination[2]},
                    static_cast<std::uint8_t>(m_CruiseSpeed))
                    ? "Driving commands sent." : "Dispatch refused: check drivers and destination.";
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Regroup")) {
            m_Status = !service.Active() && m_Convoy.Regroup() ? "Regroup command sent." : "Regroup unavailable.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Hold")) {
            m_Status = m_Convoy.Hold() ? "Hold command sent." : "Hold incomplete.";
            order.Finish(false);
            service.Cancel();
        }
        if (ImGui::Button("Clear convoy")) {
            m_Convoy.Clear();
            m_FleetRecordId = 0;
            service.Cancel();
            order.Finish(false);
            order.Cancel();
            m_Status = "Convoy cleared: vehicles released to traffic.";
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        PublishConvoyActivity();
        ImGui::TextDisabled("F7 toggles tools. Do not use during a mission.");
    }
    ImGui::End();
}
