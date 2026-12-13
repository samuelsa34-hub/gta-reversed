#include "StdInc.h"

#include "LivingWorldDebugModule.h"
#include "extensions/LivingWorld/ChauffeurBoarding.h"
#include "extensions/LivingWorld/ChauffeurAssignment.h"
#include "extensions/LivingWorld/HqConvoyOrder.h"
#include "PlayerPed.h"
#include "Pools/Pools.h"
#include "Pools/VehiclePool.h"
#include "Radar.h"

#include <imgui.h>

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
        if (!vehicle.IsAutomobile() || !vehicle.m_pDriver || vehicle.m_pDriver == player
            || vehicle.vehicleFlags.bEngineBroken || convoy.Contains(&vehicle)) {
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
        if (!car.IsAutomobile() || car.m_pDriver || car.m_nNumPassengers != 0 || car.m_nNumGettingIn != 0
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

} // namespace

void LivingWorldDebugModule::Update() {
    // Pre-render debug updates run even when F7 menu is hidden.
    // Drop destroyed vehicles first; promotes a new leader if needed.
    auto& order = livingworld::SharedHqConvoyOrder();
    order.Tick(static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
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
    ImGui::SetNextWindowSize({440.f, 335.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Convoy (experimental)", &m_IsOpen)) {
        ImGui::TextUnformatted("Existing NPC-driven cars only; no vehicle spawning.");
        ImGui::Text("Vehicles: %zu / %zu", m_Convoy.GetVehicleCount(), livingworld::ConvoyManager::MaxVehicles);
        ImGui::Text("Trip: %s", livingworld::TripStateLabel(m_Convoy.GetTripState()));
        ImGui::Text("Automatic escort recovery commands: %zu", m_Convoy.GetAutoRecoveryCount());
        if (ImGui::Button("Assign group follower as chauffeur (empty car)")) {
            if (m_Convoy.GetVehicleCount() != 0) {
                m_Status = "Clear the existing convoy first.";
            } else if (auto* player = FindPlayerPed()) {
                const auto [car, follower] = FindChauffeurCandidate(player);
                if (car && follower && livingworld::RequestFollowerAsDriver(car, follower, player)) {
                    m_Convoy.AddVehicle(car);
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
            if (!vehicle || !vehicle->m_pDriver || vehicle->m_pDriver == player) {
                m_Status = "CJ must be a passenger with an NPC driver.";
            } else {
                m_Status = m_Convoy.AddVehicle(vehicle) ? "Vehicle added." : "Vehicle cannot be registered.";
            }
        }
        if (ImGui::Button("Register nearby NPC-driven car (40m)")) {
            if (auto* vehicle = FindClosestDrivenCar(m_Convoy)) {
                m_Status = m_Convoy.AddVehicle(vehicle) ? "Vehicle added." : "Vehicle cannot be registered.";
            } else {
                m_Status = "No eligible nearby NPC vehicle found.";
            }
        }
        if (ImGui::Button("Ask CJ to board leader as passenger")) {
            m_Status = livingworld::RequestPlayerBoardAsPassenger(m_Convoy.GetLeader(), FindPlayerPed())
                ? "Boarding task requested; allow CJ to enter before dispatch."
                : "Cannot board: register a parked NPC-driven car with a free passenger seat nearby.";
        }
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
                const bool ready = driverReady && cjReady && player && player->IsAlive() &&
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
            if (order.Pending() || order.Dispatched()) {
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
            m_Status = m_Convoy.Regroup() ? "Regroup command sent." : "Regroup unavailable.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Hold")) {
            m_Status = m_Convoy.Hold() ? "Hold command sent." : "Hold incomplete.";
            order.Finish(false);
        }
        if (ImGui::Button("Clear convoy")) {
            m_Convoy.Clear();
            order.Finish(false);
            order.Cancel();
            m_Status = "Convoy cleared: vehicles released to traffic.";
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("F7 toggles tools. Do not use during a mission.");
    }
    ImGui::End();
}
