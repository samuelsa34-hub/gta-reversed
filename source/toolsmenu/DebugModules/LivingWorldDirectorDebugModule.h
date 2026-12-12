#pragma once
#include "DebugModule.h"
#include "extensions/LivingWorld/WorldDirector.h"
#include "extensions/LivingWorld/FreeRoamContractPolicy.h"
#include <cstdint>
#include <string>
#include <string_view>

class CPed;
class CPlayerPed;

// F7 lab. Its state is session-only and never alters vanilla GTA game money,
// scripted missions, wanted level, relationship system or game save files.
class LivingWorldDirectorDebugModule final : public DebugModule {
public:
    ~LivingWorldDirectorDebugModule() override;
    void Update() override;
    void RenderMenuEntry() override;
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldDirectorDebugModule"; }
private:
    void RenderContracts();
    void RenderPolice();
    void RenderSocial();
    void RenderEconomy();
    void ClearBoundLieutenant();
    bool BindNearestFollower(CPlayerPed* player);
    bool IsBoundLieutenantReady(CPlayerPed* player, std::uint32_t contactId) const;
    livingworld::WorldDirector m_World{};
    bool m_IsOpen{};
    bool m_HasWaypoint{};
    float m_Target[3]{};
    bool m_DeliveryCredited{};
    std::uint32_t m_ActiveLieutenantId{};
    // Session-only native GTA reference, cleared automatically when deleted.
    CPed* m_BoundLieutenant{};
    std::uint32_t m_BoundLieutenantContactId{};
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
