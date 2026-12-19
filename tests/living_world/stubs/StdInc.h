#pragma once
// Minimal test doubles. Field and method names mirror the real GTA Reversed
// types so ConvoyRuntime/ConvoyManager compile unchanged against them.
#include <algorithm>
#include <cstdint>

class CVector { public: float x{}, y{}, z{}; };

// Distinct values so tests can tell "not set" from a real constant.
enum eCarMission : int { MISSION_NONE = 0, MISSION_CRUISE = 1, MISSION_GOTOCOORDS = 8, MISSION_UNSET_FOR_TESTS = 99 };
enum eCarDrivingStyle : int { DRIVING_STYLE_STOP_FOR_CARS = 0, DRIVING_STYLE_UNSET_FOR_TESTS = 99 };
enum eVehicleCreatedBy : std::uint8_t { RANDOM_VEHICLE = 1, MISSION_VEHICLE = 2, PARKED_VEHICLE = 3, PERMANENT_VEHICLE = 4 };

struct CPed {
    bool isPlayer{};
    bool alive{true};
    bool IsAlive() const { return alive; }
    bool IsPlayer() const { return isPlayer; }
};

struct CVehicle;
struct MockAutoPilot {
    CVehicle* m_TargetEntity{};
    std::uint8_t m_nCruiseSpeed{};
    eCarMission m_nCarMission{MISSION_UNSET_FOR_TESTS};
    void SetCruiseSpeed(std::uint32_t v) { m_nCruiseSpeed = static_cast<std::uint8_t>(v); }
    void SetCarMission(eCarMission v) { m_nCarMission = v; }
};
struct MockVehicleFlags { bool bEngineBroken{}; };

struct CVehicle {
    CVector position{};
    CVector GetPosition() const { return position; }
    int registeredRefs{};
    CPed* m_pDriver{};
    MockVehicleFlags vehicleFlags{};
    MockAutoPilot m_autoPilot{};
    eVehicleCreatedBy m_nCreatedBy{RANDOM_VEHICLE};
    int m_nVehicleType{0};    // eVehicleType: 0 = automobile
    int m_nVehicleSubType{0};
    eVehicleCreatedBy GetCreatedBy() const { return m_nCreatedBy; }
    bool IsMissionVehicle() const { return m_nCreatedBy == MISSION_VEHICLE; }
    void SetVehicleCreatedBy(eVehicleCreatedBy v) { m_nCreatedBy = v; }
};
