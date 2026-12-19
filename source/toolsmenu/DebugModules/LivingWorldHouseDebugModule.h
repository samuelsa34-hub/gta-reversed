#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/HouseActivityPolicy.h"
#include "extensions/LivingWorld/HouseGuestManager.h"
#include "extensions/LivingWorld/HomeLifePolicy.h"
#include "extensions/LivingWorld/HomeUtilities.h"
#include "extensions/LivingWorld/EstatePropPolicy.h"
#include "extensions/LivingWorld/EstateLayoutPolicy.h"
#include "extensions/LivingWorld/EstateLiftPolicy.h"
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
    void Simulate() override;
    bool IsLivingWorld() const override { return true; }
    void RenderMenuEntry() override;
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldHouseDebugModule"; }

private:
    std::size_t AssignFollowers();
    void ClearBoundObject();
    struct OwnedProp {
        CObject* object{};
        livingworld::EstatePropKind kind{};
        livingworld::PropPose base{};
        livingworld::PropPose observed{};
        livingworld::EstatePropMotor motor{};
        int area{-1};
        int layoutIndex{-1};
    };
    static constexpr std::size_t MaxOwnedProps=12;
    std::array<OwnedProp,MaxOwnedProps> m_Props{};
    livingworld::PropPose m_PropPlacement{};
    int m_PropPlacementArea{-1};
    int m_PropKind{},m_PropSelected{};
    void RenderEstateProps();
    void UpdateEstateProps(std::uint32_t now);
    void ReleaseProp(OwnedProp& prop);
    void ClearEstateProps();
    bool PropContext() const;
    bool MoveEstateProp(OwnedProp& prop,livingworld::PropPose target);
    bool SpawnEstateProp(livingworld::EstatePropKind kind, bool exactPivot=false, int layoutIndex=-1);
    void RenderEstateLayout();
    std::vector<livingworld::SavedEstateProp> m_EstateLayout{};
    int m_LayoutSelected{};
    int m_ActivityProp{-1};
    bool EstateActivityReady() const;
    livingworld::EstateLift m_Lift{};
    int m_LiftFrom{},m_LiftTo{1};
    bool LiftSafe() const;
    void RenderEstateLift();
    void UpdateEstateLift(std::uint32_t now);
    void RenderHomeLife();
    bool HomeLifeSafe(std::uint32_t id,int area) const;
    livingworld::HomeLifeState m_HomeLife{};
    livingworld::HomeActivitySession m_HomeSession{};
    livingworld::HomeUtilities m_Utilities{};
    bool HomeUtilityContext() const;
    int m_HomeLifeArea{-1};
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
