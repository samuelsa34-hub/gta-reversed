#pragma once
#include "VehicleCargo.h"
#include "VehicleInteractionPolicy.h"

#include <cstdint>
#include <string>

class CVehicle;
class CPed;
class CPlayerPed;
class CVector;

// Game-thread helpers for the Living World vehicle workshop (F7). Every
// function validates its inputs and returns false without side effects when
// the vehicle or CJ is not in a valid state. Nothing here is persisted.
namespace livingworld::workshop {

// --- Geometry -------------------------------------------------------------
VehicleBounds Bounds(const CVehicle* vehicle);
// Zone around the vehicle where CJ stands; local coordinates are returned
// through lx/ly/lz (x = right, y = forward, z = up).
VehicleZone ZoneOf(const CVehicle* vehicle, const CPlayerPed* player, float& lx, float& ly, float& lz);
// World point just behind the boot / in front of the bonnet / beside a side.
CVector PointBehind(const CVehicle* vehicle, float extraMetres);

// --- Vehicle state (cars only: CAutomobile with a road sub-type) ------------
bool IsCar(const CVehicle* vehicle);
bool HasRearDoors(CVehicle* vehicle);
bool IsDoorMissing(CVehicle* vehicle, DoorIndex door);
bool IsDoorOpen(CVehicle* vehicle, DoorIndex door);
bool ToggleDoor(CVehicle* vehicle, DoorIndex door);
bool DetachDoor(CVehicle* vehicle, DoorIndex door);
bool ReattachDoor(CVehicle* vehicle, DoorIndex door);
bool SetWindowDown(CVehicle* vehicle, DoorIndex door, bool down);
// First call cracks the windscreen, second call shatters it.
bool SmashWindscreen(CVehicle* vehicle);
bool RepairWindscreen(CVehicle* vehicle);
int  WindscreenState(CVehicle* vehicle); // 0 intact, 1 cracked, 2 shattered, -1 none
int  TyreState(CVehicle* vehicle, WheelIndex wheel); // 0 ok, 1 burst, 2 missing, -1 none
bool PunctureTyre(CVehicle* vehicle, WheelIndex wheel);
bool ChangeTyre(CVehicle* vehicle, WheelIndex wheel);

// --- Any vehicle ------------------------------------------------------------
bool RepairEngine(CVehicle* vehicle);
bool FullRepair(CVehicle* vehicle);
bool Wash(CVehicle* vehicle);
bool Repaint(CVehicle* vehicle, int primary, int secondary);
bool IsLocked(const CVehicle* vehicle);
bool SetLocked(CVehicle* vehicle, bool locked);
bool ToggleEngine(CVehicle* vehicle);
// Cycles lights: automatic -> forced on -> forced off -> automatic.
const char* CycleLights(CVehicle* vehicle);
bool ToggleSiren(CVehicle* vehicle);

// --- Cargo backed by real game state ----------------------------------------
// Moves CJ's active weapon (with its ammo) into `hold`.
bool StoreActiveWeapon(CPlayerPed* player, CargoHold& hold, std::string& message);
// Gives the weapon stack `index` back to CJ; refuses if it would replace a
// different weapon CJ carries in the same slot.
bool RetrieveWeapon(CPlayerPed* player, CargoHold& hold, std::size_t index, std::string& message);
bool DepositCash(CargoHold& hold, std::uint32_t dollars, std::string& message);
bool WithdrawCash(CargoHold& hold, std::size_t index, std::uint32_t dollars, std::string& message);

// Dead, non-mission, on-foot NPC within `radius` metres of `point`.
CPed* FindDeadPed(const CVector& point, float radius);
// Removes the dead ped from the world and records it in `hold`.
bool LoadBody(CPed* body, CargoHold& hold, std::string& message);
// Re-creates a dead ped of `model` at `point` (unloading or digging up).
bool SpawnBody(std::uint32_t model, const CVector& point, std::string& message);

} // namespace livingworld::workshop
