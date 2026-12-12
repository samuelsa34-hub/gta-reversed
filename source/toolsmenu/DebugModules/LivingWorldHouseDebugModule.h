#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/HouseActivityPolicy.h"
#include "extensions/LivingWorld/HouseGuestManager.h"
#include "extensions/LivingWorld/HomeLifePolicy.h"
#include "extensions/LivingWorld/HomeUtilities.h"
#include <cstdint>
#include <string>
#include <string_view>

class CObject;

class LivingWorldHouseDebugModule final : public DebugModule {
public:
    ~LivingWorldHouseDebugModule() override;
    void Update() override;
    void RenderMenuEntry() override;
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldHouseDebugModule"; }

private:
    std::size_t AssignFollowers();
    void ClearBoundObject();
    void RenderHomeLife();
    bool HomeLifeSafe(std::uint32_t id,int area) const;
    livingworld::HomeLifeState m_HomeLife{};
    livingworld::HomeActivitySession m_HomeSession{};
    livingworld::HomeUtilities m_Utilities{};
    bool HomeUtilityContext() const;
    int m_HomeLifeArea{-1};
    bool m_IsOpen{};
    bool m_ReadOnly{};
    json m_RawState{};
    livingworld::HouseActivityPolicy m_House{};
    livingworld::HouseGuestManager m_Guests{};
    CObject* m_BoundObject{};
    std::uint32_t m_BoundSpot{};
    std::uint32_t m_SelectedSpot{};
    int m_StationType{};
    bool m_PartyEnabled{};
    bool m_HasDispatched{};
    std::uint32_t m_LastDispatchMs{};
    std::uint32_t m_LastGuestDispatchMs{};
    bool m_HasGuestDispatch{};
    std::size_t m_CommandsSent{};
    std::string m_Status{"Mark a house centre, then mark activity spots at reachable places."};
};
