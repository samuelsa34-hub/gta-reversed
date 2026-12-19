#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/ConvoyManager.h"
#include "extensions/LivingWorld/ChauffeurService.h"

#include <string>

// Development-only controls. NPC drivers must already exist.
class LivingWorldDebugModule final : public DebugModule {
public:
    void Simulate() override;
    bool IsLivingWorld() const override { return true; }
    void RenderMenuEntry() override;
    void RenderWindow() override;

private:
    void RenderChauffeurService();
    void PublishConvoyActivity();
    void UpdateChauffeurService(std::uint32_t now);
    bool StartChauffeurService(livingworld::ServiceKind kind, livingworld::ServicePoint target);
    bool SelectedFleetReady(CVehicle* car) const;
    std::uint32_t m_FleetRecordId{};
    bool m_HasGaragePoint{};
    livingworld::ServicePoint m_GaragePoint{};
    bool m_IsOpen{};
    livingworld::ConvoyManager m_Convoy{};
    float m_Destination[3]{};
    int m_CruiseSpeed{35};
    std::string m_Status{"Register an NPC-driven vehicle first."};
};
