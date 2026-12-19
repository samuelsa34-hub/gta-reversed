#pragma once
#include "DebugModule.h"
#include "extensions/LivingWorld/WorldDirector.h"
#include "extensions/LivingWorld/FreeRoamContractPolicy.h"
#include "extensions/LivingWorld/LieutenantRoster.h"
#include "extensions/LivingWorld/HeadquartersPolicy.h"
#include "extensions/LivingWorld/HeadquartersRoutinePolicy.h"
#include "extensions/LivingWorld/HeadquartersMeetingPolicy.h"
#include "extensions/LivingWorld/EstateStaffPolicy.h"
#include "extensions/LivingWorld/StaffRoutinePolicy.h"
#include <cstdint>
#include <string>
#include <string_view>

class CPed;
class CPlayerPed;

// F7 lab. Virtual metadata persists; native bindings are session-only. Never alters vanilla GTA game money,
// scripted missions, wanted level, relationship system or game save files.
class LivingWorldDirectorDebugModule final : public DebugModule {
public:
    LivingWorldDirectorDebugModule();
    static bool IsHouseActorReserved(const CPed* actor) noexcept;
    static bool HouseContextReady() noexcept;
    static bool SpendVehicleBudget(std::uint64_t amount) noexcept;
    static bool CreditVehicleBudget(std::uint64_t amount) noexcept;
    ~LivingWorldDirectorDebugModule() override;
    void Simulate() override;
    bool IsLivingWorld() const override { return true; }
    void RenderMenuEntry() override;
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldDirectorDebugModule"; }
private:
    inline static LivingWorldDirectorDebugModule* s_Instance{};
    void RenderContracts();
    void RenderPolice();
    void RenderSocial();
    void RenderEconomy();
    livingworld::EstateOperatingCosts OperatingCosts() const noexcept;
    void RenderHeadquarters();
    void RenderMeeting();
    void RenderTransportOrders();
    void RenderStaff();
    void UpdateStaff(CPlayerPed* player);
    void UpdateStaffRoutines(CPlayerPed* player, std::uint32_t now);
    bool BindStaffFollower(CPlayerPed* player, std::uint32_t id);
    void SyncChauffeurGate() const;
    void UpdateTransportOrder(CPlayerPed* player, std::uint32_t now);
    void UpdateMeeting(CPlayerPed* player, std::uint32_t now);
    bool MeetingContextSafe(CPlayerPed* player) const;
    void UpdateHeadquartersRoutine(CPlayerPed* player, std::uint32_t now, bool playerAlive, bool scriptedMission);
    void ClearBoundLieutenants();
    void UpdateLieutenantContracts(CPlayerPed* player, std::uint32_t now, bool playerAlive, bool scriptedMission);
    bool TargetAvailable(livingworld::FreeRoamPoint target) const;
    bool BindNearestFollower(CPlayerPed* player);
    bool IsBoundLieutenantReady(CPlayerPed* player, std::uint32_t contactId) const;
    livingworld::WorldDirector m_World{};
    bool m_IsOpen{};
    bool m_DirectorReadOnly{};
    bool m_RebaseAccountingClock{};
    json m_UnreadableDirectorState{};
    bool m_HasWaypoint{};
    float m_Target[3]{};
    bool m_DeliveryCredited{};
    livingworld::FreeRoamPoint m_DeliveryTarget{};
    // Fixed-address slots; never move registered GTA reference addresses.
    livingworld::LieutenantRoster<CPed> m_Lieutenants{};
    livingworld::HeadquartersPolicy m_Headquarters{};
    livingworld::EstateStaffRoster<CPed> m_Staff{};
    livingworld::StaffRoutineClock m_StaffRoutine{};
    int m_StaffRole{};
    int m_StaffStart{8};
    int m_StaffEnd{16};
    int m_StaffSalary{200};
    int m_HouseholdCost{};
    int m_HouseholdDraft{};
    int m_HeadquartersDuty{};
    int m_HqTransportSpeed{35};
    livingworld::HqRoutineClock m_HqRoutine{};
    struct MeetingSeat {
        std::uint32_t contactId{};
        livingworld::HeadquartersPosition position{};
    };
    livingworld::HqMeetingSession m_Meeting{};
    std::array<MeetingSeat, livingworld::HqMeetingSession::Capacity> m_MeetingSeats{};
    livingworld::HeadquartersPosition m_MeetingRoom{};
    bool m_HasMeetingRoom{};
    std::uint32_t m_MeetingLastDispatch{};
    bool m_ObserveWanted{};
    bool m_WantedBaselineReady{};
    unsigned m_LastWantedLevel{};
    bool m_HasPoliceReport{};
    std::uint32_t m_LastPoliceReportMs{};
    livingworld::EstateCycleResult m_LastCycleResult{livingworld::EstateCycleResult::NotStarted};
    int m_EvidenceType{};
    int m_Confidence{75};
    int m_SocialRole{3};
    int m_InvitationType{4};
    int m_StartTrust{60};
    int m_SelectedContactId{};
    char m_ContactName[49]{"New lieutenant"};
    char m_AssetName[65]{"Vinewood Garage"};
    int m_AssetKind{1};
    int m_AssetPrice{10'000};
    int m_AssetUpkeep{100};
    std::string m_Status{"Prototype simulated systems. Vanilla GTA state is unchanged."};
};
