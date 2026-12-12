#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/GarageRegistry.h"

#include <cstdint>
#include <string_view>

class CVehicle;

class LivingWorldGarageDebugModule final : public DebugModule {
public:
    ~LivingWorldGarageDebugModule() override;
    void RenderMenuEntry() override;
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldGarageDebugModule"; }

private:
    bool m_IsOpen{};
    livingworld::GarageRegistry m_Garage{};
    // On corrupt/unsupported input, round-trip the original JSON instead
    // of silently saving an empty registry over the user's vehicles.
    bool m_GarageReadOnly{};
    json m_UnreadableGarageState{};
    std::uint32_t m_SelectedId{};
    // Runtime-only, GTA-registered reference: automatically nulls if the
    // vehicle is destroyed. Never persisted as a pointer across saves.
    CVehicle* m_SessionCar{};
    std::uint32_t m_SessionCarId{};
    void BindSessionCar(CVehicle* car, std::uint32_t recordId);
    void ClearSessionCar();
    char m_Nickname[49]{"My car"};
    char m_Plate[13]{"LW-001"};
    char m_GarageName[33]{"Grove Street"};
    char m_TrunkItem[33]{"First aid"};
    int m_TrunkQuantity{1};
    std::string m_Status{"Register a vehicle to create a persistent garage record."};
};
