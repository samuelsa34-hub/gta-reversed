#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/HouseActivityPolicy.h"
#include "extensions/LivingWorld/HouseGuestManager.h"
#include "extensions/LivingWorld/HouseholdState.h"
#include "extensions/LivingWorld/EliteVillaCatalog.h"
#include <array>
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
    void RenderHousehold();
    void RenderEliteVillas();
    livingworld::elite::District m_EliteVillas{};
    int m_EliteSelected{};
    void RenderHouseholdRoutines();
    livingworld::household::LocalClock m_HouseClock{};
    bool m_AutoPets{}, m_AutoClean{};
    int m_SourceId{}, m_TargetId{}, m_MealId{}, m_TransferCount{1};
    struct HouseholdBinding {
        CObject* object{};
        unsigned item{};
        unsigned model{};
    };
    void ClearHouseholdBinding(HouseholdBinding& binding);
    void ClearHouseholdBindings();
    bool ValidHouseholdBinding(const HouseholdBinding& binding) const;
    std::array<HouseholdBinding, 32> m_HouseholdBindings{};
    int m_ExpectedModel{-1};
    livingworld::household::State m_Household{};
    unsigned m_SelectedItem{};
    int m_ItemKind{};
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
