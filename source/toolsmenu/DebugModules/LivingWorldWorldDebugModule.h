#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/PropertyRegistry.h"
#include "extensions/LivingWorld/GangRoutine.h"
#include "extensions/LivingWorld/LifestyleProgress.h"

#include <cstdint>
#include <string>
#include <string_view>

// F7 tool storing design metadata. Only "Gather gang" invokes existing GTA tasks.
class LivingWorldWorldDebugModule final : public DebugModule {
public:
    void RenderMenuEntry() override;
    bool IsLivingWorld() const override { return true; }
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldWorldDebugModule"; }

private:
    bool m_IsOpen{};
    livingworld::PropertyRegistry m_Properties{};
    livingworld::GangRoutine m_Gang{};
    livingworld::LifestyleProgress m_Lifestyle{};
    bool m_DataReadOnly{};
    json m_UnreadableData{};
    std::uint32_t m_SelectedProperty{};
    char m_PropertyName[49]{"Vinewood Villa"};
    int m_PropertyKind{};
    int m_RoomKind{};
    int m_FollowerSlot{};
    int m_DayActivity{1};
    int m_NightActivity{5};
    int m_Device{};
    int m_Workout{};
    int m_Minutes{15};
    std::string m_Status{"Prototype property, gang and lifestyle records."};

    void RenderProperties();
    void RenderGang();
    void RenderLifestyle();
};
