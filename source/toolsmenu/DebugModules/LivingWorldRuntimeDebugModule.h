#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/RuntimePolicy.h"

#include <string>

// F7 "Living World - Runtime": mode, safe mode, modules, session and legacy data.
// Always present, also in original and safe mode, so Living World can be turned
// back on. It never simulates anything.
class LivingWorldRuntimeDebugModule final : public DebugModule {
public:
    LivingWorldRuntimeDebugModule();
    void RenderMenuEntry() override;
    void RenderWindow() override;
    std::string_view GetID() const override { return "LivingWorldRuntimeDebugModule"; }
    json Serialize() const override { return json{{"open", m_IsOpen}}; }
    void Deserialize(const json& j) override { m_IsOpen = j.value("open", false); }

private:
    bool m_IsOpen{};
    livingworld::runtime::Settings m_Edit{};
    std::string m_Status{};
};
