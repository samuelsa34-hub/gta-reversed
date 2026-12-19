#pragma once

#include <chrono>
#include <imgui.h>
#include "DebugModule.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"

#include <functional>
#include <string>

class DebugModules : public livingworld::runtime::ModuleHost {
    static constexpr time_t MODULE_SERIALIZATION_INTERVAL_MS = 5000; //!< How often to serialize the debug module states and save them to the disk

public:
    DebugModules(ImGuiContext* ctx);
    ~DebugModules();

    //! Pre-Render updates
    void PreRenderUpdate();

    //! Living World runtime access (ModuleHost)
    void ForEachLivingWorldModule(const std::function<void(DebugModule&)>& fn) override;
    void RecreateLivingWorldModules() override;

    //! Process stuff (Including rendering)
    void Render2D();

    //! Process 3D rendering
    void Render3D();

    //! Get a debug module by type
    template<typename T>
    T* GetModule() {
        for (auto& m : m_Modules) {
            if (auto* module = dynamic_cast<T*>(m.get())) {
                return module;
            }
        }
        return nullptr;
    }

private:
    //! Creates all modules
    void CreateModules();

    //! Render menu bar stuff (FPS, etc)
    void RenderMenuBarInfo();

    //! Add a new module
    template<std::derived_from<DebugModule> T>
    void Add() {
        auto& m = m_Modules.emplace_back(std::make_unique<T>());
        m->OnImGuiInitialised(m_ImCtx);
    }

    //! Add a Living World module if the runtime enables it; remembers how to recreate it.
    template<std::derived_from<DebugModule> T>
    void AddLivingWorld(livingworld::runtime::ModuleId id) {
        if (!livingworld::runtime::Current().Enabled(id)) {
            return;
        }
        m_LivingWorldFactories.emplace_back(m_Modules.size(), [] { return std::unique_ptr<DebugModule>{std::make_unique<T>()}; });
        Add<T>();
    }

    //! Serialize the state of all debug modules
    void DoSerializeModules();

    //! Restore state of modules from serialized state
    void DoDeserializeModules();

private:
    std::vector<std::unique_ptr<DebugModule>> m_Modules{};
    ImGuiContext*                             m_ImCtx{};
    time_t                                    m_LastSerializationTimeMs{};
    bool                                      m_SerializationBlocked{};
    std::vector<std::pair<size_t, std::function<std::unique_ptr<DebugModule>()>>> m_LivingWorldFactories{};
    std::string                               m_LastWrittenState{};           //!< LW-005: skip identical writes
    std::filesystem::file_time_type           m_LastWrittenTime{};            //!< LW-005: re-read only if changed outside
    json                                      m_CachedStates{};
};
