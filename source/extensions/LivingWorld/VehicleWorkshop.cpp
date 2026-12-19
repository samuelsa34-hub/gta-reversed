#include "StdInc.h"

#include "VehicleWorkshop.h"
#include "ConvoyRuntime.h"

#include "Automobile.h"
#include "DamageManager.h"
#include "PlayerPed.h"
#include "WeaponInfo.h"
#include "Population.h"
#include "Streaming.h"
#include "Pools/Pools.h"
#include "Pools/PedPool.h"
#include "Events/EventDeath.h"
#include "Enums/eCarWheel.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace livingworld::workshop {
namespace {

float Dot(const CVector& a, const CVector& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

CAutomobile* AsCar(CVehicle* vehicle) {
    return IsCar(vehicle) ? static_cast<CAutomobile*>(vehicle) : nullptr;
}

eDoors ToDoor(DoorIndex door) {
    return static_cast<eDoors>(static_cast<std::uint8_t>(door));
}

eCarWheel ToWheel(WheelIndex wheel) {
    return static_cast<eCarWheel>(static_cast<std::uint8_t>(wheel));
}

// Weapon and ped models must be resident before the game can use them. LW-007: the
// model is only requested (no blocking load); callers ask the player to retry.
bool EnsureModelLoaded(int32 model) {
    if (model <= 0) return true;
    if (!CStreaming::IsModelLoaded(model)) {
        CStreaming::RequestModel(model, 0); // ordinary request: nothing stays pinned if the player gives up
    }
    return CStreaming::IsModelLoaded(model);
}

} // namespace

// --- Geometry -----------------------------------------------------------------

VehicleBounds Bounds(const CVehicle* vehicle) {
    if (!vehicle) return {};
    const auto* col = vehicle->GetColModel();
    if (!col) return {};
    const auto& box = col->GetBoundingBox();
    return {box.m_vecMin.x, box.m_vecMax.x, box.m_vecMin.y, box.m_vecMax.y,
            box.m_vecMin.z, box.m_vecMax.z};
}

VehicleZone ZoneOf(const CVehicle* vehicle, const CPlayerPed* player, float& lx, float& ly, float& lz) {
    lx = ly = lz = std::numeric_limits<float>::quiet_NaN();
    if (!vehicle || !player) return VehicleZone::None;
    const bool inside = player->bInVehicle && player->m_pVehicle == vehicle;
    const CVector delta = player->GetPosition() - vehicle->GetPosition();
    lx = Dot(delta, vehicle->GetRight());
    ly = Dot(delta, vehicle->GetForward());
    lz = Dot(delta, vehicle->GetUp());
    return ClassifyVehicleZone(lx, ly, lz, Bounds(vehicle), inside);
}

CVector PointBehind(const CVehicle* vehicle, float extraMetres) {
    const auto b = Bounds(vehicle);
    const float back = ValidBounds(b) ? b.minY - extraMetres : -2.5f - extraMetres;
    return vehicle->GetPosition() + vehicle->GetForward() * back;
}

// --- Cars ---------------------------------------------------------------------

bool IsCar(const CVehicle* vehicle) {
    return vehicle && vehicle->IsAutomobile() &&
        ConvoyRuntime::Classify(vehicle) == VehicleClass::RoadCar;
}

bool HasRearDoors(CVehicle* vehicle) {
    auto* car = AsCar(vehicle);
    return car && !car->IsDoorMissing(DOOR_LEFT_REAR) &&
        car->m_aCarNodes[CDamageManager::GetCarNodeIndexFromDoor(DOOR_LEFT_REAR)] != nullptr;
}

bool IsDoorMissing(CVehicle* vehicle, DoorIndex door) {
    auto* car = AsCar(vehicle);
    return !car || car->IsDoorMissing(ToDoor(door)) ||
        car->m_aCarNodes[CDamageManager::GetCarNodeIndexFromDoor(ToDoor(door))] == nullptr;
}

bool IsDoorOpen(CVehicle* vehicle, DoorIndex door) {
    auto* car = AsCar(vehicle);
    return car && !IsDoorMissing(vehicle, door) && !car->IsDoorClosed(ToDoor(door));
}

bool ToggleDoor(CVehicle* vehicle, DoorIndex door) {
    auto* car = AsCar(vehicle);
    if (!car || IsDoorMissing(vehicle, door)) return false;
    const auto d = ToDoor(door);
    const float ratio = car->IsDoorClosed(d) ? 1.f : 0.f;
    car->OpenDoor(nullptr, CDamageManager::GetCarNodeIndexFromDoor(d), d, ratio, true);
    return true;
}

bool DetachDoor(CVehicle* vehicle, DoorIndex door) {
    auto* car = AsCar(vehicle);
    if (!car || IsDoorMissing(vehicle, door)) return false;
    const auto d = ToDoor(door);
    car->PopDoor(CDamageManager::GetCarNodeIndexFromDoor(d), d, true);
    return true;
}

bool ReattachDoor(CVehicle* vehicle, DoorIndex door) {
    auto* car = AsCar(vehicle);
    if (!car) return false;
    const auto d = ToDoor(door);
    const auto node = CDamageManager::GetCarNodeIndexFromDoor(d);
    if (!car->m_aCarNodes[node]) return false; // the model has no such door
    car->FixDoor(node, d);
    return true;
}

bool SetWindowDown(CVehicle* vehicle, DoorIndex door, bool down) {
    if (!IsCar(vehicle) || door == DoorIndex::Bonnet || door == DoorIndex::Boot ||
        IsDoorMissing(vehicle, door)) return false;
    const auto node = static_cast<uint8>(CDamageManager::GetCarNodeIndexFromDoor(ToDoor(door)));
    // Same mechanism the game uses for drive-bys: the door glass stops rendering.
    if (down) vehicle->SetWindowOpenFlag(node);
    else vehicle->ClearWindowOpenFlag(node);
    return true;
}

int WindscreenState(CVehicle* vehicle) {
    auto* car = AsCar(vehicle);
    if (!car || !car->m_aCarNodes[CAR_WINDSCREEN]) return -1;
    switch (car->GetDamageManager().GetPanelStatus(WINDSCREEN_PANEL)) {
    case DAMSTATE_OK: return 0;
    case DAMSTATE_OPENED:
    case DAMSTATE_DAMAGED: return 1;
    case DAMSTATE_OPENED_DAMAGED: return 2;
    default: return -1;
    }
}

bool SmashWindscreen(CVehicle* vehicle) {
    auto* car = AsCar(vehicle);
    const int state = WindscreenState(vehicle);
    if (!car || state < 0 || state == 2) return false;
    // Cracked first (shatter sound), then fully shattered with glass shards.
    car->GetDamageManager().SetPanelStatus(WINDSCREEN_PANEL,
        state == 0 ? DAMSTATE_OPENED : DAMSTATE_OPENED_DAMAGED);
    car->SetPanelDamage(WINDSCREEN_PANEL, true);
    return true;
}

bool RepairWindscreen(CVehicle* vehicle) {
    auto* car = AsCar(vehicle);
    if (!car || WindscreenState(vehicle) <= 0) return false;
    car->FixPanel(CAR_WINDSCREEN, WINDSCREEN_PANEL);
    return true;
}

int TyreState(CVehicle* vehicle, WheelIndex wheel) {
    auto* car = AsCar(vehicle);
    if (!car) return -1;
    switch (car->GetDamageManager().GetWheelStatus(ToWheel(wheel))) {
    case WHEEL_STATUS_OK: return 0;
    case WHEEL_STATUS_BURST: return 1;
    case WHEEL_STATUS_MISSING: return 2;
    default: return 1;
    }
}

bool PunctureTyre(CVehicle* vehicle, WheelIndex wheel) {
    auto* car = AsCar(vehicle);
    if (!car || TyreState(vehicle, wheel) != 0) return false;
    return car->BurstTyre(static_cast<uint8>(CarWheelToCarPiece(ToWheel(wheel))), true);
}

bool ChangeTyre(CVehicle* vehicle, WheelIndex wheel) {
    auto* car = AsCar(vehicle);
    if (!car || TyreState(vehicle, wheel) <= 0) return false;
    car->FixTyre(ToWheel(wheel));
    return true;
}

// --- Any vehicle --------------------------------------------------------------

bool RepairEngine(CVehicle* vehicle) {
    if (!vehicle || vehicle->m_fHealth <= 0.f) return false; // wrecks stay wrecks
    vehicle->m_fHealth = std::min(1000.f, vehicle->m_fHealth + 350.f);
    if (auto* car = AsCar(vehicle)) car->GetDamageManager().SetEngineStatus(0);
    vehicle->vehicleFlags.bEngineBroken = false;
    return true;
}

bool FullRepair(CVehicle* vehicle) {
    if (!vehicle || vehicle->m_fHealth <= 0.f) return false;
    vehicle->Fix();
    vehicle->m_fHealth = 1000.f;
    vehicle->vehicleFlags.bEngineBroken = false;
    return true;
}

bool Wash(CVehicle* vehicle) {
    if (!vehicle) return false;
    vehicle->m_fDirtLevel = 0.f;
    return true;
}

bool Repaint(CVehicle* vehicle, int primary, int secondary) {
    if (!vehicle || !ValidCarColour(primary) || !ValidCarColour(secondary)) return false;
    vehicle->m_nPrimaryColor = static_cast<uint8>(primary);
    vehicle->m_nSecondaryColor = static_cast<uint8>(secondary);
    return true;
}

bool IsLocked(const CVehicle* vehicle) {
    return vehicle && vehicle->m_nDoorLock == CARLOCK_LOCKED;
}

bool SetLocked(CVehicle* vehicle, bool locked) {
    if (!vehicle) return false;
    vehicle->m_nDoorLock = locked ? CARLOCK_LOCKED : CARLOCK_UNLOCKED;
    return true;
}

bool ToggleEngine(CVehicle* vehicle) {
    if (!vehicle || vehicle->vehicleFlags.bEngineBroken) return false;
    vehicle->vehicleFlags.bEngineOn = vehicle->vehicleFlags.bEngineOn ? 0 : 1;
    return true;
}

const char* CycleLights(CVehicle* vehicle) {
    if (!vehicle) return "No vehicle.";
    switch (vehicle->m_nOverrideLights) {
    case NO_CAR_LIGHT_OVERRIDE:
        vehicle->m_nOverrideLights = static_cast<uint8>(FORCE_CAR_LIGHTS_ON);
        return "Lights forced on.";
    case FORCE_CAR_LIGHTS_ON:
        vehicle->m_nOverrideLights = static_cast<uint8>(FORCE_CAR_LIGHTS_OFF);
        return "Lights forced off.";
    default:
        vehicle->m_nOverrideLights = static_cast<uint8>(NO_CAR_LIGHT_OVERRIDE);
        return "Lights back to automatic.";
    }
}

bool ToggleSiren(CVehicle* vehicle) {
    if (!vehicle || !vehicle->UsesSiren()) return false;
    vehicle->vehicleFlags.bSirenOrAlarm = vehicle->vehicleFlags.bSirenOrAlarm ? 0 : 1;
    return true;
}

// --- Cargo backed by game state -------------------------------------------------

bool StoreActiveWeapon(CPlayerPed* player, CargoHold& hold, std::string& message) {
    if (!player || !player->IsAlive()) {
        message = "CJ is unavailable.";
        return false;
    }
    auto& weapon = player->GetActiveWeapon();
    const auto type = static_cast<std::uint32_t>(weapon.GetType());
    if (type == WEAPON_UNARMED || !IsStorableWeapon(type)) {
        message = "CJ is not holding a weapon that can be stored.";
        return false;
    }
    const auto ammo = std::clamp<std::uint32_t>(weapon.GetTotalAmmo(), 1u, MaxAmmoPerStack);
    if (!hold.Add(CargoKind::Weapon, type, ammo)) {
        message = "No room for this weapon here.";
        return false;
    }
    player->ClearWeapon(static_cast<eWeaponType>(type));
    message = std::string(WeaponDisplayName(type)) + " stored with " + std::to_string(ammo) + " rounds.";
    return true;
}

bool RetrieveWeapon(CPlayerPed* player, CargoHold& hold, std::size_t index, std::string& message) {
    if (!player || !player->IsAlive() || index >= hold.Items().size() ||
        hold.Items()[index].kind != CargoKind::Weapon) {
        message = "Select a stored weapon; CJ must be alive.";
        return false;
    }
    const auto type = static_cast<eWeaponType>(hold.Items()[index].detail);
    const auto& carried = player->GetWeapon(type);
    if (carried.GetType() != WEAPON_UNARMED && carried.GetType() != type) {
        message = "CJ already carries another weapon in that slot: store it first.";
        return false;
    }
    const auto* info = CWeaponInfo::GetWeaponInfo(type);
    const int32 model = info ? info->m_nModelId1 : -1;
    if (!EnsureModelLoaded(model)) {
        message = "Weapon model is still loading, try again.";
        return false;
    }
    const auto taken = hold.Take(index, hold.Items()[index].quantity);
    if (!taken) return false;
    player->GiveWeapon(type, taken->quantity, true);
    if (model > 0) CStreaming::SetModelIsDeletable(model);
    message = std::string(WeaponDisplayName(taken->detail)) + " taken back.";
    return true;
}

bool DepositCash(CargoHold& hold, std::uint32_t dollars, std::string& message) {
    auto& info = FindPlayerInfo();
    if (!dollars || info.m_nMoney < 0 || static_cast<std::uint32_t>(info.m_nMoney) < dollars) {
        message = "CJ does not have that much cash.";
        return false;
    }
    if (!hold.Add(CargoKind::Cash, 0, dollars)) {
        message = "No room for that much cash here.";
        return false;
    }
    info.m_nMoney -= static_cast<int32>(dollars);
    message = "$" + std::to_string(dollars) + " stashed.";
    return true;
}

bool WithdrawCash(CargoHold& hold, std::size_t index, std::uint32_t dollars, std::string& message) {
    if (index >= hold.Items().size() || hold.Items()[index].kind != CargoKind::Cash || !dollars) {
        message = "Select the cash stack.";
        return false;
    }
    auto& info = FindPlayerInfo();
    const auto room = static_cast<std::uint32_t>(std::numeric_limits<int32>::max() - std::max(info.m_nMoney, 0));
    const auto taken = hold.Take(index, std::min(dollars, room));
    if (!taken) return false;
    info.m_nMoney += static_cast<int32>(taken->quantity);
    message = "$" + std::to_string(taken->quantity) + " taken.";
    return true;
}

// --- Bodies ---------------------------------------------------------------------

CPed* FindDeadPed(const CVector& point, float radius) {
    auto* pool = GetPedPool();
    if (!pool) return nullptr;
    CPed* best = nullptr;
    float bestDistance = radius;
    for (auto& ped : pool->GetAllValid()) {
        // Only ambient NPCs that are already dead: never the player, never a
        // ped a mission script owns, never anyone sitting in a vehicle.
        if (ped.IsPlayer() || ped.IsAlive() || !ped.IsStateDying() || ped.bInVehicle ||
            !ped.IsCreatedBy(PED_GAME)) continue;
        const float distance = (ped.GetPosition() - point).Magnitude();
        if (distance <= bestDistance) {
            bestDistance = distance;
            best = &ped;
        }
    }
    return best;
}

bool LoadBody(CPed* body, CargoHold& hold, std::string& message) {
    if (!body || body->IsAlive() || body->IsPlayer() || !body->IsCreatedBy(PED_GAME)) {
        message = "No dead body next to the boot.";
        return false;
    }
    const auto model = static_cast<std::uint32_t>(body->GetModelIndex());
    if (!hold.Add(CargoKind::Body, model, 1)) {
        message = "Not enough room: a body needs 40 units of free space.";
        return false;
    }
    CPopulation::RemovePed(body); // removes it from the world and deletes it
    message = "Body loaded.";
    return true;
}

bool SpawnBody(std::uint32_t model, const CVector& point, std::string& message) {
    const auto modelId = static_cast<eModelID>(model);
    if (!EnsureModelLoaded(static_cast<int32>(model))) {
        message = "Ped model is still loading, try again.";
        return false;
    }
    auto* ped = CPopulation::AddPed(
        CPopulation::IsFemale(modelId) ? PED_TYPE_CIVFEMALE : PED_TYPE_CIVMALE, modelId, point, false);
    CStreaming::SetModelIsDeletable(static_cast<int32>(model));
    if (!ped) {
        message = "The game could not place the body here (ped pool full?).";
        return false;
    }
    ped->m_fHealth = 0.f;
    ped->GetEventGroup().Add(CEventDeath{false});
    message = "Body placed.";
    return true;
}

} // namespace livingworld::workshop
