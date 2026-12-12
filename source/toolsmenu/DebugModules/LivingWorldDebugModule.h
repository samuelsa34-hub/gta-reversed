#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/ConvoyManager.h"

#include <string>

// Development-only controls. NPC drivers must already exist.
class LivingWorldDebugModule final : public DebugModule {
public:
    void Update() override;
    void RenderMenuEntry() override;
    void RenderWindow() override;

private:
    bool m_IsOpen{};
    livingworld::ConvoyManager m_Convoy{};
    float m_Destination[3]{};
    int m_CruiseSpeed{35};
    std::string m_Status{"Register an NPC-driven vehicle first."};
};
