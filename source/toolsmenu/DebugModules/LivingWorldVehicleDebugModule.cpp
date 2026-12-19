#include "StdInc.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"
#include "extensions/LivingWorld/ReservationHooks.h"

#include "LivingWorldVehicleDebugModule.h"
#include "extensions/LivingWorld/ConvoyRuntime.h"
#include "extensions/LivingWorld/VehicleWorkshop.h"
#include "PlayerPed.h"
#include "Pools/Pools.h"
#include "Pools/VehiclePool.h"
#include "TaskSimpleDuck.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

using namespace livingworld;
namespace ws = livingworld::workshop;

namespace {

// Registers a GTA reference and checks the game really stored it (the
// reference pool can be full); on failure the slot is cleared.
template<class T>
bool RegisterVerified(T*& slot) {
    if (!slot) return false;
    CEntity::SafeRegisterRef(slot);
    const auto address = reinterpret_cast<CEntity**>(&slot);
    for (auto* ref = slot->m_pReferences; ref; ref = ref->m_pNext) {
        if (ref->m_ppEntity == address) return true;
    }
    slot = nullptr;
    return false;
}

bool PlayerCanWork(const CPlayerPed* player) {
    return player && player->IsAlive() && !CTheScripts::IsPlayerOnAMission();
}

const char* TyreLabel(int state) {
    return state == 0 ? "OK" : state == 1 ? "BURST" : state == 2 ? "MISSING" : "-";
}

constexpr const char* AddableKinds[] = {"Drugs", "Sports gear (basketballs...)", "Toolkit", "Spare wheel", "Shovel", "Misc"};
constexpr CargoKind AddableKindValues[] = {CargoKind::Drugs, CargoKind::SportsGear, CargoKind::Toolkit,
                                           CargoKind::SpareWheel, CargoKind::Shovel, CargoKind::Misc};

} // namespace

LivingWorldVehicleDebugModule::LivingWorldVehicleDebugModule() {
    s_Instance = this;
}

bool LivingWorldVehicleDebugModule::IsKeptForCargo(const CVehicle* vehicle) noexcept {
    if (!vehicle || !s_Instance) return false;
    for (const auto& t : s_Instance->m_Tracked) {
        if (t.vehicle == vehicle && t.protectedByUs) return true;
    }
    return false;
}

LivingWorldVehicleDebugModule::~LivingWorldVehicleDebugModule() {
    if (s_Instance == this) s_Instance = nullptr;
    CEntity::SafeCleanUpRef(m_ProgressBody);
    m_ProgressBody = nullptr;
    for (auto& t : m_Tracked) ReleaseSlot(t);
}

// --- Save state (LW-021) ------------------------------------------------------------

json LivingWorldVehicleDebugModule::Serialize() const {
    std::vector<CargoItem> items = m_Recovered;
    for (const auto& t : m_Tracked) {
        for (const auto* hold : {&t.boot, &t.glovebox, &t.roof, &t.saddlebags}) AppendItems(items, *hold);
    }
    json cargo = json::array();
    for (const auto& item : items) {
        cargo.push_back({{"kind", static_cast<int>(item.kind)}, {"detail", item.detail},
                         {"quantity", item.quantity}, {"label", item.label}});
    }
    json burials = json::array();
    for (const auto& b : m_Burials) burials.push_back({{"x", b.x}, {"y", b.y}, {"z", b.z}, {"model", b.model}});
    return json{{"format", 1}, {"open", m_IsOpen}, {"cargo", cargo}, {"burials", burials}};
}

void LivingWorldVehicleDebugModule::Deserialize(const json& state) {
    if (!state.is_object() || state.value("format", 0) != 1) return;
    m_IsOpen = state.value("open", false);
    if (const auto it = state.find("cargo"); it != state.end() && it->is_array()) {
        for (const auto& c : *it) {
            if (!c.is_object()) continue;
            const auto kind = static_cast<CargoKind>(c.value("kind", 255) & 0xFF);
            const auto detail = c.value("detail", 0u);
            const auto quantity = c.value("quantity", 0u);
            if (!ValidCargoItem(kind, detail, quantity)) continue;
            auto label = c.value("label", std::string{});
            if (label.size() > 32) label.resize(32);
            m_Recovered.push_back({kind, detail, quantity, std::move(label)});
        }
    }
    if (const auto it = state.find("burials"); it != state.end() && it->is_array()) {
        for (const auto& b : *it) {
            if (!b.is_object() || m_Burials.size() >= MaxBurials) continue;
            m_Burials.push_back({b.value("x", 0.f), b.value("y", 0.f), b.value("z", 0.f), b.value("model", 0u)});
        }
    }
    if (!m_Recovered.empty()) {
        m_Status = "Cargo restored from your save: move it into a vehicle (Recovered cargo).";
    }
}

void LivingWorldVehicleDebugModule::RenderRecovered(CVehicle* vehicle) {
    if (m_Recovered.empty()) return;
    std::uint32_t cash = 0;
    for (const auto& item : m_Recovered) if (item.kind == CargoKind::Cash) cash += item.quantity;
    ImGui::TextColored({.4f, .9f, .4f, 1.f}, "Recovered cargo: %zu stack(s), $%u included.", m_Recovered.size(), cash);
    ImGui::TextWrapped("Vehicles are not saved by the game; their cargo was kept here.");
    ImGui::BeginDisabled(!vehicle);
    if (ImGui::Button("Move recovered cargo into this vehicle") && vehicle) {
        if (auto* t = Track(vehicle)) {
            std::size_t moved = 0;
            for (auto* hold : {&t->boot, &t->glovebox, &t->roof, &t->saddlebags}) moved += MoveInto(*hold, m_Recovered);
            UpdateProtection(*t);
            m_Status = m_Recovered.empty() ? "All recovered cargo moved into this vehicle."
                     : moved ? "Part of the recovered cargo moved; the rest does not fit here."
                     : "Nothing fits in this vehicle.";
        } else {
            m_Status = "This vehicle is used by another Living World module.";
        }
    }
    ImGui::EndDisabled();
    ImGui::Separator();
}

// --- Tracking -------------------------------------------------------------------

CVehicle* LivingWorldVehicleDebugModule::FindTarget(CPlayerPed* player) const {
    if (!player) return nullptr;
    if (player->bInVehicle && player->m_pVehicle) return player->m_pVehicle;
    auto* pool = GetVehiclePool();
    if (!pool) return nullptr;
    CVehicle* best = nullptr;
    float bestDistance = 9.f;
    for (auto& vehicle : pool->GetAllValid()) {
        const float d = (vehicle.GetPosition() - player->GetPosition()).Magnitude();
        if (d >= bestDistance) continue;
        float lx, ly, lz;
        if (ws::ZoneOf(&vehicle, player, lx, ly, lz) == VehicleZone::None) continue;
        best = &vehicle;
        bestDistance = d;
    }
    return best;
}

LivingWorldVehicleDebugModule::Tracked* LivingWorldVehicleDebugModule::Find(const CVehicle* vehicle) {
    if (!vehicle) return nullptr;
    for (auto& t : m_Tracked) if (t.vehicle == vehicle) return &t;
    return nullptr;
}

LivingWorldVehicleDebugModule::Tracked* LivingWorldVehicleDebugModule::Track(CVehicle* vehicle) {
    if (auto* existing = Find(vehicle)) return existing;
    if (!vehicle) return nullptr;
    // A vehicle driven by another Living World module (convoy, chauffeur) is not a workshop car.
    if (!livingworld::reservation::Allowed(vehicle, livingworld::reservation::Owner::Workshop)) return nullptr;
    // Reuse a free slot, else recycle a slot with no cargo.
    Tracked* slot = nullptr;
    for (auto& t : m_Tracked) if (!t.vehicle) { slot = &t; break; }
    if (!slot) {
        for (auto& t : m_Tracked) if (!t.HasCargo()) { ReleaseSlot(t); slot = &t; break; }
    }
    if (!slot) return nullptr;
    *slot = Tracked{};
    slot->vehicle = vehicle;
    if (!RegisterVerified(slot->vehicle)) return nullptr;
    slot->kind = ConvoyRuntime::Classify(vehicle);
    slot->boot = CargoHold{slot->kind, CargoCompartment::Boot};
    slot->glovebox = CargoHold{slot->kind, CargoCompartment::Glovebox};
    slot->roof = CargoHold{slot->kind, CargoCompartment::RoofRack};
    slot->saddlebags = CargoHold{slot->kind, CargoCompartment::Saddlebags};
    return slot;
}

void LivingWorldVehicleDebugModule::ReleaseSlot(Tracked& t) {
    if (t.vehicle && t.protectedByUs && t.vehicle->IsMissionVehicle()) {
        t.vehicle->SetVehicleCreatedBy(static_cast<eVehicleCreatedBy>(t.originalCreatedBy));
    }
    livingworld::reservation::Release(t.vehicle, livingworld::reservation::Owner::Workshop);
    CEntity::SafeCleanUpRef(t.vehicle);
    t = Tracked{};
}

// A vehicle that holds cargo is kept in the world (mission vehicle) so the
// streamer does not delete it with CJ's weapons, money or a body inside.
void LivingWorldVehicleDebugModule::UpdateProtection(Tracked& t) {
    if (!t.vehicle) return;
    using livingworld::reservation::Owner;
    if (t.HasCargo()) livingworld::reservation::TryReserve(t.vehicle, Owner::Workshop);
    else livingworld::reservation::Release(t.vehicle, Owner::Workshop);
    if (t.HasCargo()) {
        if (!t.vehicle->IsMissionVehicle()) {
            if (!t.protectedByUs) t.originalCreatedBy = static_cast<std::uint8_t>(t.vehicle->GetCreatedBy());
            t.vehicle->SetVehicleCreatedBy(MISSION_VEHICLE);
            t.protectedByUs = true;
        }
    } else if (t.protectedByUs) {
        if (t.vehicle->IsMissionVehicle()) {
            t.vehicle->SetVehicleCreatedBy(static_cast<eVehicleCreatedBy>(t.originalCreatedBy));
        }
        t.protectedByUs = false;
    }
}

bool LivingWorldVehicleDebugModule::HasItem(const Tracked& t, CargoKind kind) const {
    return t.boot.Has(kind) || t.roof.Has(kind) || t.saddlebags.Has(kind) || t.glovebox.Has(kind);
}

bool LivingWorldVehicleDebugModule::ConsumeItem(Tracked& t, CargoKind kind) {
    for (auto* hold : {&t.boot, &t.roof, &t.saddlebags, &t.glovebox}) {
        if (const auto index = hold->FindKind(kind)) return hold->Take(*index, 1).has_value();
    }
    return false;
}

// --- Timed actions ----------------------------------------------------------------

bool LivingWorldVehicleDebugModule::Begin(WorkshopAction action, Tracked& t, CPlayerPed* player, bool crouch) {
    if (m_Progress.action != WorkshopAction::None) {
        m_Status = "Finish the current job first.";
        return false;
    }
    if (!PlayerCanWork(player) || player->bInVehicle) {
        m_Status = "CJ must be on foot and off scripted missions.";
        return false;
    }
    const auto p = player->GetPosition();
    m_Progress = {action, static_cast<std::uint32_t>(CTimer::GetTimeInMS()), p.x, p.y, p.z};
    m_ProgressSlot = static_cast<std::size_t>(&t - m_Tracked.data());
    if (crouch) {
        const auto duration = static_cast<uint16>(std::min<std::uint32_t>(WorkshopDurationMs(action), 60'000u));
        player->GetTaskManager().SetTaskSecondary(new CTaskSimpleDuck{DUCK_STANDALONE, duration}, TASK_SECONDARY_DUCK);
    }
    m_Status = std::string(WorkshopActionName(action)) + "... stay next to the vehicle.";
    return true;
}

void LivingWorldVehicleDebugModule::Cancel(const char* reason) {
    m_Progress = {};
    CEntity::SafeCleanUpRef(m_ProgressBody);
    m_ProgressBody = nullptr;
    m_Status = reason;
}

void LivingWorldVehicleDebugModule::Complete() {
    const auto action = m_Progress.action;
    m_Progress = {};
    auto& t = m_Tracked[m_ProgressSlot];
    auto* vehicle = t.vehicle;
    std::string message;
    bool ok = false;
    if (!vehicle) {
        m_Status = "The vehicle is gone.";
        return;
    }
    switch (action) {
    case WorkshopAction::Wash: ok = ws::Wash(vehicle); message = "Washed and shining."; break;
    case WorkshopAction::Repaint:
        ok = ws::Repaint(vehicle, m_ProgressColour1, m_ProgressColour2); message = "New paint applied."; break;
    case WorkshopAction::FullRepair: ok = ws::FullRepair(vehicle); message = "Fully repaired."; break;
    case WorkshopAction::RepairEngine: ok = ws::RepairEngine(vehicle); message = "Engine repaired (+350 health)."; break;
    case WorkshopAction::ReattachDoor:
        ok = ws::ReattachDoor(vehicle, m_ProgressDoor);
        message = std::string("Refitted the ") + DoorName(m_ProgressDoor) + ".";
        break;
    case WorkshopAction::RepairWindscreen: ok = ws::RepairWindscreen(vehicle); message = "New windscreen fitted."; break;
    case WorkshopAction::ChangeWheel:
        // The spare is only used up if the wheel was actually replaced.
        ok = HasItem(t, CargoKind::SpareWheel) && ws::ChangeTyre(vehicle, m_ProgressWheel) &&
             ConsumeItem(t, CargoKind::SpareWheel);
        message = std::string("Changed the ") + WheelName(m_ProgressWheel) + " wheel (spare used).";
        break;
    case WorkshopAction::LoadBody:
        ok = ws::LoadBody(m_ProgressBody, t.boot, message);
        if (ok) m_ProgressBody = nullptr; // deleted by the game: no reference left to clean
        break;
    case WorkshopAction::UnloadBody:
        if (const auto index = t.boot.FindKind(CargoKind::Body)) {
            const auto model = t.boot.Items()[*index].detail;
            ok = ws::SpawnBody(model, ws::PointBehind(vehicle, 1.6f), message) && t.boot.Take(*index, 1).has_value();
        } else message = "No body in the boot.";
        break;
    case WorkshopAction::BuryBody:
        if (const auto index = t.boot.FindKind(CargoKind::Body); index && HasItem(t, CargoKind::Shovel)) {
            const auto model = t.boot.Items()[*index].detail;
            const auto spot = ws::PointBehind(vehicle, 2.5f);
            if (m_Burials.size() < MaxBurials && t.boot.Take(*index, 1)) {
                m_Burials.push_back({spot.x, spot.y, spot.z, model});
                ok = true;
                message = "Body buried behind the vehicle. The spot is listed under Burials.";
            } else message = "Too many burial sites recorded this session.";
        } else message = "Needs a body in the boot and a shovel.";
        break;
    case WorkshopAction::ExhumeBody:
        if (m_ProgressBurial < m_Burials.size() && HasItem(t, CargoKind::Shovel)) {
            const auto site = m_Burials[m_ProgressBurial];
            ok = ws::SpawnBody(site.model, CVector{site.x, site.y, site.z}, message);
            if (ok) m_Burials.erase(m_Burials.begin() + static_cast<std::ptrdiff_t>(m_ProgressBurial));
        } else message = "Needs a shovel and a recorded burial site.";
        break;
    case WorkshopAction::None: break;
    }
    CEntity::SafeCleanUpRef(m_ProgressBody);
    m_ProgressBody = nullptr;
    UpdateProtection(t);
    m_Status = ok ? message : (message.empty() ? std::string("The job could not be finished.") : message);
}

// --- Update -------------------------------------------------------------------------

void LivingWorldVehicleDebugModule::Simulate() {
    // Vehicles the game destroyed: their registered reference is now null.
    for (auto& t : m_Tracked) {
        if (!t.vehicle && t.HasCargo()) {
            t = Tracked{};
            m_Status = "A vehicle with cargo was destroyed: its contents are lost.";
        } else if (t.vehicle) {
            UpdateProtection(t); // another tool may have reset its ownership
        }
    }
    if (m_Progress.action == WorkshopAction::None) return;
    auto* player = FindPlayerPed();
    const auto p = player ? player->GetPosition() : CVector{};
    const bool playerOk = PlayerCanWork(player) && !player->bInVehicle &&
        m_ProgressSlot < m_Tracked.size() && m_Tracked[m_ProgressSlot].vehicle;
    switch (TickWorkshop(m_Progress, static_cast<std::uint32_t>(CTimer::GetTimeInMS()), playerOk, p.x, p.y, p.z)) {
    case WorkshopTick::Completed: Complete(); break;
    case WorkshopTick::Cancelled: Cancel("Job interrupted: CJ moved away, got in a vehicle or a mission started."); break;
    default: break;
    }
}

void LivingWorldVehicleDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Vehicle Workshop", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

// --- UI -------------------------------------------------------------------------------

void LivingWorldVehicleDebugModule::RenderStatus(CVehicle* vehicle, VehicleZone zone) {
    const auto kind = ConvoyRuntime::Classify(vehicle);
    ImGui::Text("Vehicle: model %u | %s | health %.0f | %s", vehicle->GetModelIndex(),
        VehicleClassName(kind), vehicle->m_fHealth, ws::IsLocked(vehicle) ? "LOCKED" : "unlocked");
    ImGui::Text("CJ position: %s", VehicleZoneName(zone));
    if (ws::IsCar(vehicle)) {
        ImGui::Text("Tyres FL %s | FR %s | RL %s | RR %s",
            TyreLabel(ws::TyreState(vehicle, WheelIndex::FrontLeft)), TyreLabel(ws::TyreState(vehicle, WheelIndex::FrontRight)),
            TyreLabel(ws::TyreState(vehicle, WheelIndex::RearLeft)), TyreLabel(ws::TyreState(vehicle, WheelIndex::RearRight)));
        const int ws_ = ws::WindscreenState(vehicle);
        ImGui::Text("Windscreen: %s", ws_ == 0 ? "intact" : ws_ == 1 ? "cracked" : ws_ == 2 ? "shattered" : "none");
    }
}

void LivingWorldVehicleDebugModule::RenderExterior(Tracked& t, VehicleZone zone, CPlayerPed* player) {
    auto* vehicle = t.vehicle;
    const bool outside = zone != VehicleZone::Inside && zone != VehicleZone::None;
    if (ImGui::Button(ws::IsLocked(vehicle) ? "Unlock doors" : "Lock doors")) {
        ws::SetLocked(vehicle, !ws::IsLocked(vehicle));
        m_Status = ws::IsLocked(vehicle) ? "Doors locked." : "Doors unlocked.";
    }
    ImGui::BeginDisabled(!outside);
    ImGui::SameLine();
    if (ImGui::Button("Wash")) Begin(WorkshopAction::Wash, t, player, false);
    ImGui::InputInt("Primary colour (0-126)", &m_Colour1);
    ImGui::InputInt("Secondary colour (0-126)", &m_Colour2);
    if (ImGui::Button("Repaint")) {
        if (!ValidCarColour(m_Colour1) || !ValidCarColour(m_Colour2)) {
            m_Status = "Colours must be between 0 and 126.";
        } else if (Begin(WorkshopAction::Repaint, t, player, false)) {
            m_ProgressColour1 = m_Colour1;
            m_ProgressColour2 = m_Colour2;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Full repair (toolkit)")) {
        if (!HasItem(t, CargoKind::Toolkit)) m_Status = "Put a toolkit in this vehicle first.";
        else Begin(WorkshopAction::FullRepair, t, player, true);
    }
    if (zone == VehicleZone::Front || !ws::IsCar(vehicle)) {
        if (ImGui::Button("Repair engine (toolkit, under the bonnet)")) {
            if (!HasItem(t, CargoKind::Toolkit)) m_Status = "Put a toolkit in this vehicle first.";
            else Begin(WorkshopAction::RepairEngine, t, player, true);
        }
    }
    ImGui::EndDisabled();
}

void LivingWorldVehicleDebugModule::RenderDoorsAndWheels(Tracked& t, VehicleZone zone, float lx, float ly, CPlayerPed* player) {
    auto* vehicle = t.vehicle;
    if (!ws::IsCar(vehicle)) {
        ImGui::TextDisabled("Doors, windows and wheel changes: cars only.");
        return;
    }
    // Bonnet from the front, boot from the rear, side doors from the sides.
    DoorIndex door = DoorIndex::LeftFront;
    bool hasDoor = true;
    switch (zone) {
    case VehicleZone::Front: door = DoorIndex::Bonnet; break;
    case VehicleZone::Rear: door = DoorIndex::Boot; break;
    case VehicleZone::Left:
    case VehicleZone::Right: door = NearestSideDoor(lx, ly, ws::HasRearDoors(vehicle)); break;
    default: hasDoor = false; break;
    }
    if (hasDoor) {
        ImGui::Text("Nearest: %s%s", DoorName(door), ws::IsDoorMissing(vehicle, door) ? " (missing)" : "");
        if (!ws::IsDoorMissing(vehicle, door)) {
            if (ImGui::Button(ws::IsDoorOpen(vehicle, door) ? "Close it" : "Open it")) {
                m_Status = ws::ToggleDoor(vehicle, door) ? "Done." : "This part cannot move.";
            }
            ImGui::SameLine();
            if (ImGui::Button("Rip it off")) {
                m_Status = ws::DetachDoor(vehicle, door) ? "Torn off." : "Cannot be removed.";
            }
            if (door != DoorIndex::Bonnet && door != DoorIndex::Boot) {
                ImGui::SameLine();
                if (ImGui::Button("Window down")) m_Status = ws::SetWindowDown(vehicle, door, true) ? "Window down." : "No window here.";
                ImGui::SameLine();
                if (ImGui::Button("Window up")) m_Status = ws::SetWindowDown(vehicle, door, false) ? "Window up." : "No window here.";
            }
        } else if (ImGui::Button("Refit it (toolkit)")) {
            if (!HasItem(t, CargoKind::Toolkit)) m_Status = "Put a toolkit in this vehicle first.";
            else if (Begin(WorkshopAction::ReattachDoor, t, player, true)) m_ProgressDoor = door;
        }
    }
    if (zone == VehicleZone::Front) {
        if (ImGui::Button("Smash the windscreen")) {
            m_Status = ws::SmashWindscreen(vehicle) ? "Glass breaks." : "Nothing left to break.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Replace windscreen (toolkit)")) {
            if (!HasItem(t, CargoKind::Toolkit)) m_Status = "Put a toolkit in this vehicle first.";
            else if (ws::WindscreenState(vehicle) <= 0) m_Status = "The windscreen is fine.";
            else Begin(WorkshopAction::RepairWindscreen, t, player, true);
        }
    }
    if (zone == VehicleZone::Left || zone == VehicleZone::Right) {
        const auto wheel = NearestWheel(lx, ly);
        ImGui::Text("Nearest wheel: %s (%s)", WheelName(wheel), TyreLabel(ws::TyreState(vehicle, wheel)));
        if (ImGui::Button("Puncture this tyre")) {
            m_Status = ws::PunctureTyre(vehicle, wheel) ? "Tyre punctured." : "Already flat or bulletproof.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Change this wheel (spare wheel)")) {
            if (ws::TyreState(vehicle, wheel) <= 0) m_Status = "This wheel is fine.";
            else if (!HasItem(t, CargoKind::SpareWheel)) m_Status = "No spare wheel in this vehicle.";
            else if (Begin(WorkshopAction::ChangeWheel, t, player, true)) m_ProgressWheel = wheel;
        }
    }
}

void LivingWorldVehicleDebugModule::RenderInside(Tracked& t, CPlayerPed* player) {
    auto* vehicle = t.vehicle;
    const bool driver = vehicle->m_pDriver == player;
    ImGui::BeginDisabled(!driver);
    if (ImGui::Button(vehicle->vehicleFlags.bEngineOn ? "Engine off" : "Engine on")) {
        m_Status = ws::ToggleEngine(vehicle) ? "Engine switched." : "The engine is broken.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Lights")) m_Status = ws::CycleLights(vehicle);
    ImGui::SameLine();
    if (ImGui::Button("Siren")) m_Status = ws::ToggleSiren(vehicle) ? "Siren switched." : "No siren on this vehicle.";
    ImGui::EndDisabled();
    if (!driver) ImGui::TextDisabled("Engine, lights and siren: CJ must be the driver.");
    if (ws::IsCar(vehicle)) {
        if (ImGui::Button("All windows down")) {
            for (auto d : {DoorIndex::LeftFront, DoorIndex::RightFront, DoorIndex::LeftRear, DoorIndex::RightRear})
                ws::SetWindowDown(vehicle, d, true);
            m_Status = "Windows down.";
        }
        ImGui::SameLine();
        if (ImGui::Button("All windows up")) {
            for (auto d : {DoorIndex::LeftFront, DoorIndex::RightFront, DoorIndex::LeftRear, DoorIndex::RightRear})
                ws::SetWindowDown(vehicle, d, false);
            m_Status = "Windows up.";
        }
    }
}

void LivingWorldVehicleDebugModule::RenderHold(Tracked& t, CargoHold& hold, CPlayerPed* player, bool canUseRealCargo) {
    ImGui::PushID(&hold);
    ImGui::Text("%s: %u / %u units", CargoCompartmentName(hold.Compartment()), hold.Used(), hold.Capacity());
    for (std::size_t i = 0; i < hold.Items().size(); ++i) {
        const auto& item = hold.Items()[i];
        ImGui::PushID(static_cast<int>(i));
        if (item.kind == CargoKind::Cash) {
            ImGui::BulletText("%s: $%u", item.label.c_str(), item.quantity);
        } else if (item.kind == CargoKind::Weapon) {
            ImGui::BulletText("%s (%u rounds)", item.label.c_str(), item.quantity);
        } else {
            ImGui::BulletText("%s x%u", item.label.c_str(), item.quantity);
        }
        ImGui::SameLine();
        if (item.kind == CargoKind::Weapon) {
            if (ImGui::SmallButton("Take")) {
                std::string message;
                ws::RetrieveWeapon(player, hold, i, message);
                m_Status = message;
            }
        } else if (item.kind == CargoKind::Cash) {
            if (ImGui::SmallButton("Take amount")) {
                std::string message;
                ws::WithdrawCash(hold, i, static_cast<std::uint32_t>(std::max(m_CashAmount, 0)), message);
                m_Status = message;
            }
        } else if (item.kind != CargoKind::Body) {
            if (ImGui::SmallButton("Take one")) {
                hold.Take(i, 1);
                m_Status = "Taken out.";
            }
        }
        ImGui::PopID();
        if (hold.Items().size() <= i) break; // the stack we just emptied is gone
    }
    if (canUseRealCargo && CargoAllowedIn(CargoKind::Weapon, hold.Compartment())) {
        if (ImGui::Button("Put CJ's current weapon here")) {
            std::string message;
            ws::StoreActiveWeapon(player, hold, message);
            m_Status = message;
        }
        ImGui::SameLine();
        if (ImGui::Button("Stash cash")) {
            std::string message;
            ws::DepositCash(hold, static_cast<std::uint32_t>(std::max(m_CashAmount, 0)), message);
            m_Status = message;
        }
    }
    ImGui::PopID();
    UpdateProtection(t);
}

void LivingWorldVehicleDebugModule::RenderBodies(Tracked& t, VehicleZone zone, CPlayerPed* player) {
    auto* vehicle = t.vehicle;
    if (!t.boot.Capacity()) {
        ImGui::TextDisabled("No room for a body in this vehicle.");
        return;
    }
    if (ws::IsCar(vehicle) && zone != VehicleZone::Rear) {
        ImGui::TextDisabled("Stand at the boot to load or unload.");
        return;
    }
    if (ImGui::Button("Load the dead body lying here")) {
        auto* body = ws::FindDeadPed(ws::PointBehind(vehicle, 0.8f), 3.f);
        if (!body) {
            m_Status = "No dead body within 3m of the boot (ambient NPCs only).";
        } else if (!t.boot.CanAdd(CargoKind::Body, body->GetModelIndex(), 1)) {
            m_Status = "Not enough room: a body needs 40 free units.";
        } else if (Begin(WorkshopAction::LoadBody, t, player, true)) {
            m_ProgressBody = body;
            if (!RegisterVerified(m_ProgressBody)) Cancel("Could not track the body, try again.");
        }
    }
    const bool hasBody = t.boot.Has(CargoKind::Body);
    ImGui::BeginDisabled(!hasBody);
    ImGui::SameLine();
    if (ImGui::Button("Unload it here")) Begin(WorkshopAction::UnloadBody, t, player, true);
    ImGui::SameLine();
    if (ImGui::Button("Bury it (shovel)")) {
        if (!HasItem(t, CargoKind::Shovel)) m_Status = "Put a shovel in this vehicle first.";
        else if (player->GetAreaCode() != AREA_CODE_NORMAL_WORLD) m_Status = "Not indoors.";
        else Begin(WorkshopAction::BuryBody, t, player, true);
    }
    ImGui::EndDisabled();
    if (!m_Burials.empty()) {
        ImGui::Text("Burials this session: %zu", m_Burials.size());
        const auto p = player->GetPosition();
        for (std::size_t i = 0; i < m_Burials.size(); ++i) {
            const auto& b = m_Burials[i];
            const float dx = b.x - p.x, dy = b.y - p.y;
            const float distance = std::sqrt(dx * dx + dy * dy);
            ImGui::PushID(static_cast<int>(i) + 1000);
            ImGui::BulletText("%.0f, %.0f (%.0fm away)", b.x, b.y, distance);
            if (distance <= 4.f) {
                ImGui::SameLine();
                if (ImGui::SmallButton("Dig up (shovel)")) {
                    if (!HasItem(t, CargoKind::Shovel)) m_Status = "Put a shovel in this vehicle first.";
                    else if (Begin(WorkshopAction::ExhumeBody, t, player, true)) m_ProgressBurial = i;
                }
            }
            ImGui::PopID();
        }
    }
}

void LivingWorldVehicleDebugModule::RenderWindow() {
    if (!m_IsOpen) return;
    if (livingworld::runtime::RenderBlockedWindow("Living World - Vehicle Workshop (experimental)", &m_IsOpen)) return;
    ImGui::SetNextWindowSize({560.f, 620.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Vehicle Workshop (experimental)", &m_IsOpen)) {
        auto* player = FindPlayerPed();
        auto* vehicle = FindTarget(player);
        if (m_Progress.action != WorkshopAction::None) {
            ImGui::Text("%s", WorkshopActionName(m_Progress.action));
            ImGui::ProgressBar(WorkshopFraction(m_Progress, static_cast<std::uint32_t>(CTimer::GetTimeInMS())));
            if (ImGui::Button("Stop")) Cancel("Job stopped.");
            ImGui::Separator();
        }
        RenderRecovered(vehicle);
        if (!vehicle) {
            ImGui::TextWrapped("No vehicle within reach. Stand right next to one (or get in).");
        } else if (!PlayerCanWork(player)) {
            ImGui::TextWrapped("Disabled while CJ is dead or during a scripted mission.");
        } else if (auto* t = Track(vehicle)) {
            float lx, ly, lz;
            const auto zone = ws::ZoneOf(vehicle, player, lx, ly, lz);
            RenderStatus(vehicle, zone);
            ImGui::Separator();
            ImGui::BeginDisabled(m_Progress.action != WorkshopAction::None);
            if (ImGui::CollapsingHeader("Exterior", ImGuiTreeNodeFlags_DefaultOpen)) RenderExterior(*t, zone, player);
            if (zone != VehicleZone::Inside && ImGui::CollapsingHeader("Doors, glass and wheels", ImGuiTreeNodeFlags_DefaultOpen)) {
                RenderDoorsAndWheels(*t, zone, lx, ly, player);
            }
            if (zone == VehicleZone::Inside && ImGui::CollapsingHeader("Inside", ImGuiTreeNodeFlags_DefaultOpen)) {
                RenderInside(*t, player);
            }
            if (ImGui::CollapsingHeader("Storage", ImGuiTreeNodeFlags_DefaultOpen)) {
                const bool atBoot = !ws::IsCar(vehicle) || zone == VehicleZone::Rear;
                if (t->boot.Capacity() && atBoot && zone != VehicleZone::Inside) RenderHold(*t, t->boot, player, true);
                if (t->saddlebags.Capacity() && zone != VehicleZone::Inside) RenderHold(*t, t->saddlebags, player, true);
                if (t->roof.Capacity() && (zone == VehicleZone::Left || zone == VehicleZone::Right || zone == VehicleZone::Roof))
                    RenderHold(*t, t->roof, player, false);
                if (t->glovebox.Capacity() && zone == VehicleZone::Inside) RenderHold(*t, t->glovebox, player, true);
                if (ws::IsCar(vehicle) && zone != VehicleZone::Rear && zone != VehicleZone::Inside)
                    ImGui::TextDisabled("Boot: stand behind the car. Glovebox: get in. Roof rack: stand beside it.");

                // Inventory items (no matching game object): drugs, basketballs, tools...
                ImGui::Combo("Item", &m_ItemKind, AddableKinds, static_cast<int>(std::size(AddableKinds)));
                ImGui::InputInt("Quantity", &m_ItemQuantity);
                ImGui::InputText("Label (optional)", m_ItemLabel, sizeof(m_ItemLabel));
                ImGui::InputInt("Cash amount ($)", &m_CashAmount);
                if (ImGui::Button("Put item in the nearest compartment")) {
                    const auto kind = AddableKindValues[std::clamp(m_ItemKind, 0, static_cast<int>(std::size(AddableKindValues)) - 1)];
                    const auto quantity = static_cast<std::uint32_t>(std::max(m_ItemQuantity, 0));
                    CargoHold* hold = zone == VehicleZone::Inside ? &t->glovebox
                        : t->saddlebags.Capacity() ? &t->saddlebags
                        : (zone == VehicleZone::Left || zone == VehicleZone::Right || zone == VehicleZone::Roof) && t->roof.Capacity() ? &t->roof
                        : (atBoot ? &t->boot : nullptr);
                    if (!hold) m_Status = "Stand at the boot, beside the roof rack, or get in for the glovebox.";
                    else m_Status = hold->Add(kind, 0, quantity, m_ItemLabel)
                        ? std::string("Stored in the ") + CargoCompartmentName(hold->Compartment()) + "."
                        : "Does not fit (space, quantity or compartment).";
                    UpdateProtection(*t);
                }
            }
            if (zone != VehicleZone::Inside && ImGui::CollapsingHeader("Bodies")) RenderBodies(*t, zone, player);
            ImGui::EndDisabled();
        } else {
            ImGui::TextWrapped("Too many vehicles already hold cargo (16 max). Empty one first.");
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Session only: cargo is lost if the vehicle is destroyed or the game is restarted.");
    }
    ImGui::End();
}
