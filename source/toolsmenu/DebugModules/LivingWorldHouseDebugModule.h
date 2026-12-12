#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/HouseActivityPolicy.h"
#include <cstdint>
#include <string>
#include <string_view>

class LivingWorldHouseDebugModule final : public DebugModule {
public:
    void Update() override;
    void RenderMenuEntry() override;
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldHouseDebugModule"; }

private:
    std::size_t AssignFollowers();
    bool m_IsOpen{};
    bool m_ReadOnly{};
    json m_RawState{};
    livingworld::HouseActivityPolicy m_House{};
    std::uint32_t m_SelectedSpot{};
    int m_StationType{};
    bool m_PartyEnabled{};
    bool m_HasDispatched{};
    std::uint32_t m_LastDispatchMs{};
    std::size_t m_CommandsSent{};
    std::string m_Status{"Mark a house centre, then mark activity spots at reachable places."};
};
