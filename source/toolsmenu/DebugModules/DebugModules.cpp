#include "StdInc.h"

#include <fstream>
#include <system_error>
#include "DebugStateFileIO.h"

#include "DebugModules.h"
#include "imgui.h"

#include "CollisionDebugModule.h"
#include "CheatDebugModule.h"
#include "PedDebugModule.h"
#include "Script/MissionDebugModule.h"
#include "Audio/CutsceneTrackManagerDebugModule.h"
#include "Audio/AmbienceTrackManagerDebugModule.h"
#include "Audio/Entities/PoliceScannerAudioEntityDebugModule.h"
#include "Audio/Entities/VehicleAudioEntityDebugModule.hpp"
#include "Audio/UserRadioTrackDebugModule.h"
#include "CStreamingDebugModule.h"
#include "CPickupsDebugModule.h"
#include "CDarkelDebugModule.h"
#include "HooksDebugModule/HooksDebugModule.h"
#include "CTeleportDebugModule.h"
#include "LivingWorldDebugModule.h"
#include "LivingWorldGarageDebugModule.h"
#include "LivingWorldWorldDebugModule.h"
#include "LivingWorldDirectorDebugModule.h"
#include "LivingWorldHouseDebugModule.h"
#include "LivingWorldVehicleDebugModule.h"
#include "LivingWorldRuntimeDebugModule.h"
#include "ParticleDebugModule.h"
#include "PostEffectsDebugModule.h"
#include "PoolsDebugModule.h"
#include "TimeCycleDebugModule.h"
#include "CullZonesDebugModule.h"
#include "TextDebugModule.h"
#include "ProcObjectDebugModule.h"
#include "SpawnerDebugModule.hpp"
#include "ImGuiDebugModule.hpp"
#include "ScriptDebugModule.hpp"
#include "CloudsDebugModule.hpp"
#include "AudioZonesDebugModule.h"
#include "WeaponDebugModule.hpp"
#include "CheckpointsDebugModule.hpp"
#include "BugsDebugModule.hpp"
#include "TwoDEffectsDebugModule.hpp"
#include "VehicleInfoDebugModule.h"
#include "CoverPointsDebugModule.hpp"
#include "LoadMonitorDebugModule.hpp"
#include "DoorDebugModule.hpp"
#include "CFontDebugModule.h"
#include "Audio/SoundManagerDebugModule.hpp"
#include "Audio/AudioDebugModule.hpp"

DebugModules::DebugModules(ImGuiContext* ctx) :
    m_ImCtx(ctx)
{
    livingworld::runtime::Startup(); // mode, modules, safe mode: decided before modules exist
    CreateModules();
    livingworld::runtime::Attach(this);
}

DebugModules::~DebugModules() {
    DoSerializeModules();
    livingworld::runtime::Detach(this);
    livingworld::runtime::OnCleanShutdown();
}

void DebugModules::ForEachLivingWorldModule(const std::function<void(DebugModule&)>& fn) {
    for (const auto& [index, factory] : m_LivingWorldFactories) {
        if (index < m_Modules.size() && m_Modules[index]) {
            fn(*m_Modules[index]);
        }
    }
}

void DebugModules::RecreateLivingWorldModules() {
    for (const auto& [index, factory] : m_LivingWorldFactories) {
        if (index >= m_Modules.size()) {
            continue;
        }
        m_Modules[index].reset(); // destroy first: modules keep static instance pointers
        m_Modules[index] = factory();
        m_Modules[index]->OnImGuiInitialised(m_ImCtx);
    }
}

void DebugModules::PreRenderUpdate() {
    for (auto& module : m_Modules) {
        module->Update();
    }

    // Handle DebugModule serialization
    const auto now = CTimer::GetTimeInMS();
    if ((now - m_LastSerializationTimeMs) >= MODULE_SERIALIZATION_INTERVAL_MS) {
        DoSerializeModules();
        m_LastSerializationTimeMs = now;
    }
}

void DebugModules::Render2D() {
    ImGui::BeginMainMenuBar();
    for (auto& module : m_Modules) {
        module->RenderMenuEntry();
    }
    RenderMenuBarInfo();
    ImGui::EndMainMenuBar();

    for (auto& module : m_Modules) {
        module->RenderWindow();
    }
}

void DebugModules::Render3D() {
    ZoneScoped;

    for (auto& module : m_Modules) {
        module->Render3D();
    }
}

void DebugModules::CreateModules() {
    // "Tools" menu
    Add<TeleportDebugModule>();
    Add<SpawnerDebugModule>();
    Add<MissionDebugModule>();
    Add<CheatDebugModule>();
    {
        using livingworld::runtime::ModuleId;
        Add<LivingWorldRuntimeDebugModule>(); // always present: mode, safe mode, session, legacy import
        AddLivingWorld<LivingWorldDebugModule>(ModuleId::Convoy);
        AddLivingWorld<LivingWorldGarageDebugModule>(ModuleId::Garage);
        AddLivingWorld<LivingWorldWorldDebugModule>(ModuleId::World);
        AddLivingWorld<LivingWorldDirectorDebugModule>(ModuleId::Director);
        AddLivingWorld<LivingWorldHouseDebugModule>(ModuleId::House);
        AddLivingWorld<LivingWorldVehicleDebugModule>(ModuleId::Vehicle);
    }

    // "Settings" menu
    Add<HooksDebugModule>();
    Add<PostEffectsDebugModule>();
    Add<notsa::debugmodules::BugsDebugModule>();

    // "Visualization" menu
    Add<CollisionDebugModule>();
    Add<PedDebugModule>();

    // "Stats" menu
    Add<PoolsDebugModule>();
    Add<CStreamingDebugModule>();

    // "Extra" menu (Put your extra debug modules here, unless they might be useful in general)
    Add<DarkelDebugModule>();
    Add<CPickupsDebugModule>();
    Add<PoliceScannerAudioEntityDebugModule>();
    Add<notsa::debugmodules::VehicleAudioEntityDebugModule>();
    Add<notsa::debugmodules::AudioDebugModule>();
    Add<AmbienceTrackManagerDebugModule>();
    Add<CutsceneTrackManagerDebugModule>();
    Add<UserRadioTrackDebugModule>();
    Add<notsa::debugmodules::ScriptDebugModule>();
    Add<notsa::debugmodules::CloudsDebugModule>();
    Add<notsa::debugmodules::WeaponDebugModule>();
    Add<ParticleDebugModule>();
    Add<TextDebugModule>();
    Add<notsa::debugmodules::CheckpointsDebugModule>();
    Add<ProcObjectDebugModule>();
    Add<VehicleInfoDebugModule>();
    Add<notsa::debugmodules::SoundManagerDebugModule>();
    Add<notsa::debugmodules::LoadMonitorDebugModule>();
    Add<notsa::debugmodules::DoorDebugModule>();
    Add<FontDebugModule>();

    // Stuff that is present in multiple menus
    Add<notsa::debugmodules::TwoDEffectsDebugModule>(); // Visualization + Extra
    Add<notsa::debugmodules::CoverPointsDebugModule>(); // Visualization + Extra
    Add<TimeCycleDebugModule>(); // Visualization + Extra
    Add<CullZonesDebugModule>(); // Visualization + Extra
    Add<COcclusionDebugModule>(); // Visualization + Extra
    Add<AudioZonesDebugModule>(); // Visualization + Extra
    Add<notsa::debugmodules::ImGuiDebugModule>(); // Stats + Extra

    // Restore state of modules
    DoDeserializeModules();
}

void DebugModules::RenderMenuBarInfo() {
    const auto& io = ImGui::GetIO();

    ImGui::SameLine(ImGui::GetWindowWidth() - 280.f);

    // Draw this first, cause FPS fluctuates (and would move this text)
    ImGui::Text("F7 / Ctrl + M |");

    // TODO: V-Sync (Use IsVSyncActive()) - How to get VSync target FPS?
    //       Can't use `RsGlobal.frameLimit`, because there's an active vsync limit (coming from somewhere lol)
    const auto MaxFrameRate = FrontEndMenuManager.m_bPrefsFrameLimiter ? (float)RsGlobal.frameLimit : 60.f;
    const auto FrameRateProg = std::max(invLerp(MaxFrameRate * 0.30f, MaxFrameRate, io.Framerate), 0.f);
    ImGui::PushStyleColor(ImGuiCol_Text, { std::max(0.f, 1.f - FrameRateProg), std::min(1.f, FrameRateProg), 0.f, 1.f });
    ImGui::Text("%.1f FPS [%.2f ms]", io.Framerate, io.Framerate ? 1000.f / io.Framerate : 0.f); // Calculate frametime from framerate (to make the next less wobbly as the io.DeltaTime varies a lot otherwise)
    ImGui::PopStyleColor();
}

void DebugModules::DoSerializeModules() {
    // When the on-disk JSON is corrupt, refuse to overwrite it automatically.
    // The user can restore from DebugModules.json.bak or repair it manually.
    if (m_SerializationBlocked) {
        return;
    }

    const std::filesystem::path filename{"DebugModules.json"};
    json states = json::object();

    // LW-005: re-read only when the file changed since our last write (external edit,
    // other version); otherwise reuse the cached content. Unknown entries are kept.
    std::error_code ec;
    const bool exists = std::filesystem::exists(filename, ec);
    if (ec) {
        m_SerializationBlocked = true;
        NOTSA_LOG_ERR("Cannot inspect DebugModules.json; automatic saving disabled: {}", ec.message());
        return;
    }
    const auto mtime = exists ? std::filesystem::last_write_time(filename, ec) : std::filesystem::file_time_type{};
    if (exists && (ec || m_LastWrittenState.empty() || mtime != m_LastWrittenTime)) {
        std::ifstream input{filename, std::ios::binary};
        if (!input) {
            m_SerializationBlocked = true;
            NOTSA_LOG_ERR("Cannot read DebugModules.json; automatic saving disabled to protect data.");
            return;
        }
        try {
            input >> states;
            if (!states.is_object()) {
                m_SerializationBlocked = true;
                NOTSA_LOG_ERR("DebugModules.json is not a JSON object; automatic saving disabled.");
                return;
            }
        } catch (const json::exception& e) {
            m_SerializationBlocked = true;
            NOTSA_LOG_ERR("Invalid DebugModules.json; automatic saving disabled: {}", e.what());
            return;
        }
        m_LastWrittenState.clear(); // content changed outside: compare against nothing
    } else if (exists) {
        states = m_CachedStates;
    }

    // Only overwrite known modules; preserve unrecognized entries for other
    // versions/mods. A serialization exception must never truncate the file.
    // Living World modules are excluded: their state follows native save slots.
    try {
        for (const auto& module : m_Modules) {
            const auto id = module->GetID();
            if (!id.empty() && !module->IsLivingWorld()) {
                states[id] = module->Serialize();
            }
        }
        auto output = states.dump(2);
        if (exists && output == m_LastWrittenState) {
            return; // nothing changed: no disk write
        }
        std::string error;
        if (!livingworld::debugstate::AtomicWriteWithBackup(filename, output, error)) {
            NOTSA_LOG_ERR("Unable to safely save DebugModules.json: {}", error);
            return;
        }
        m_CachedStates = std::move(states);
        m_LastWrittenState = std::move(output);
        m_LastWrittenTime = std::filesystem::last_write_time(filename, ec);
    } catch (const json::exception& e) {
        NOTSA_LOG_ERR("Debug module serialization failed; original file retained: {}", e.what());
    }
}

void DebugModules::DoDeserializeModules() {
    json states;

    // Missing file is normal on first run. If it exists but is unreadable,
    // disable autosave rather than overwriting the user's settings.
    const std::filesystem::path filename{"DebugModules.json"};
    std::ifstream input{filename, std::ios::binary};
    if (!input) {
        std::error_code ec;
        const bool exists = std::filesystem::exists(filename, ec);
        if (exists || ec) {
            m_SerializationBlocked = true;
            NOTSA_LOG_ERR("Cannot read DebugModules.json; automatic saving disabled.");
        }
        return;
    }

    try {
        input >> states;
        if (!states.is_object()) {
            m_SerializationBlocked = true;
            NOTSA_LOG_ERR("DebugModules.json root is not an object; automatic saving disabled.");
            return;
        }
    } catch (const json::exception& e) {
        m_SerializationBlocked = true;
        NOTSA_LOG_ERR("Invalid DebugModules.json; automatic saving disabled: {}", e.what());
        NOTSA_LOG_ERR("The original file has been left untouched. Restore from DebugModules.json.bak or repair it manually.");
        return;
    }

    for (const auto& module : m_Modules) {
        const auto id = module->GetID();
        if (id.empty() || module->IsLivingWorld()) {
            continue; // Living World state comes from the save slot, not from here
        }
        const auto state = states.find(id);
        if (state == states.end()) {
            continue;
        }
        try {
            module->Deserialize(*state);
            module->OnDeserialized();
        } catch (const json::exception& e) {
            m_SerializationBlocked = true;
            NOTSA_LOG_ERR("JSON exception while deserializing module {}; automatic saving disabled: {}", id, e.what());
        }
    }
}
