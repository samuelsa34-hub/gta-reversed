#include "StdInc.h"

#include "LivingWorldRuntimeDebugModule.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"
#include "extensions/LivingWorld/EntityReservationsGame.h"

using namespace livingworld::runtime;

LivingWorldRuntimeDebugModule::LivingWorldRuntimeDebugModule() :
    m_Edit{LoadedSettings()}
{
}

void LivingWorldRuntimeDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Runtime", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldRuntimeDebugModule::RenderWindow() {
    if (!m_IsOpen) return;
    ImGui::SetNextWindowSize({520.f, 470.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Runtime", &m_IsOpen)) {
        const auto& cur = Current();
        const auto mode = ModeName(cur.mode);
        ImGui::Text("Mode this run: %.*s", static_cast<int>(mode.size()), mode.data());
        if (cur.safe == SafeReason::Requested) {
            ImGui::TextColored({1.f, .7f, .2f, 1.f}, "SAFE MODE (requested by the launcher): Living World is off.");
        } else if (cur.safe == SafeReason::PreviousStartIncomplete) {
            ImGui::TextColored({1.f, .7f, .2f, 1.f}, "SAFE MODE (automatic): the previous start never reached a game.");
            ImGui::TextWrapped("Start a game normally, then restart to leave safe mode.");
        }
        ImGui::Text("Native fixes (LW-001/LW-002): %s", cur.nativeFixes ? "on" : "off (reference behaviour)");
        const auto gate = GateMessage(CurrentGate());
        ImGui::Text("Simulation: %.*s", static_cast<int>(gate.size()), gate.data());
        ImGui::Text("Session #%u: %s", SessionGeneration(), LastSessionMessage().c_str());
        ImGui::Text("Reserved entities: %zu   Issued tasks: %zu",
                    livingworld::reservation::Entities().Count(), livingworld::reservation::IssuedTasks().Count());
        ImGui::Separator();

        ImGui::TextWrapped("Configuration (LivingWorld/config.json) - applies on the next start:");
        int modeIndex = static_cast<int>(m_Edit.mode);
        ImGui::RadioButton("Original (reference engine)", &modeIndex, static_cast<int>(Mode::Original));
        ImGui::RadioButton("Living World", &modeIndex, static_cast<int>(Mode::LivingWorld));
        ImGui::RadioButton("Experimental", &modeIndex, static_cast<int>(Mode::Experimental));
        m_Edit.mode = static_cast<Mode>(modeIndex);
        for (const auto& m : Modules) {
            auto& wanted = m_Edit.modules[Index(m.id)];
            bool on = wanted.value_or(m_Edit.mode == Mode::Experimental || !m.experimental);
            const std::string label = std::string{m.key} + (m.experimental ? " (experimental)" : "");
            if (ImGui::Checkbox(label.c_str(), &on)) wanted = on;
        }
        bool fixes = m_Edit.nativeFixes.value_or(m_Edit.mode == Mode::Experimental);
        if (ImGui::Checkbox("Native fixes LW-001/LW-002 (changes original game behaviour)", &fixes)) m_Edit.nativeFixes = fixes;
        ImGui::Checkbox("Automatic safe mode after an incomplete start", &m_Edit.autoSafeMode);
        if (ImGui::Button("Save configuration")) {
            std::string error;
            m_Status = SaveSettings(m_Edit, error) ? "Saved. Restart the game to apply." : "Not saved: " + error;
        }
        ImGui::Separator();

        ImGui::TextWrapped("Data from versions before v0.4 (kept in DebugModules.json) was copied to LivingWorld/legacy/.");
        ImGui::BeginDisabled(!LegacyDataAvailable() || !ActivitiesAllowed());
        if (ImGui::Button("Import legacy Living World data into this game")) {
            ImportLegacyData(m_Status);
        }
        ImGui::EndDisabled();
        if (!m_Status.empty()) ImGui::TextWrapped("%s", m_Status.c_str());
    }
    ImGui::End();
}
