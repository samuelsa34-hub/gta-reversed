#pragma once
#include <algorithm>
class CVector { public: float x{}, y{}, z{}; };
struct MockAutoPilot {
    unsigned char cruiseSpeed{};
    int mission{1};
    void SetCruiseSpeed(unsigned char v) { cruiseSpeed = v; }
    void SetCarMission(int v) { mission = v; }
};
struct MockVehicleFlags { bool bEngineBroken{}; };
struct CVehicle {
    CVector position{};
    CVector GetPosition() const { return position; }
    int registeredRefs{};
    void* m_pDriver{};
    MockVehicleFlags vehicleFlags{};
    MockAutoPilot m_autoPilot{};
};
constexpr int MISSION_NONE = 0;
constexpr int DRIVING_STYLE_STOP_FOR_CARS = 0;
