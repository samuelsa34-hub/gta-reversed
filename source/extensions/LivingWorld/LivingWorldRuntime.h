#pragma once

// Living World runtime (LW-003, LW-004, LW-006).
//
// * Simulation runs from CGame::Process (game tick), never from the ImGui render
//   loop, and only when a world is loaded and the game is not paused, in a menu,
//   loading, in a cutscene or a replay.
// * Living World data follows native save slots (see SessionTracker.h).
// * Modes (original / living_world / experimental), per-module activation, a safe
//   mode (LW_SAFE_MODE=1 from the launcher, or automatic after an incomplete start)
//   and the opt-in native fixes come from LivingWorld/config.json and the launcher.
// * At start-up the runtime writes LivingWorld/session.json with the launcher's
//   nonce and the process id, so the launcher can confirm this very process loaded
//   the engine.

#include "RuntimePolicy.h"
#include "SessionTracker.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

class DebugModule;

namespace livingworld::runtime {

//! Implemented by DebugModules: gives the runtime access to the Living World modules.
class ModuleHost {
public:
    virtual ~ModuleHost() = default;
    virtual void ForEachLivingWorldModule(const std::function<void(DebugModule&)>& fn) = 0;
    //! Destroy and re-create every enabled Living World module (fresh, empty state).
    virtual void RecreateLivingWorldModules() = 0;
};

//! Reads config and environment, decides the mode, writes session.json. Idempotent.
void Startup();
const Effective& Current() noexcept;
const Settings& LoadedSettings() noexcept;
bool SaveSettings(const Settings& settings, std::string& error);
std::filesystem::path DataDir();

void Attach(ModuleHost* host);
void Detach(ModuleHost* host);
void OnCleanShutdown();

//! CGame::Process, once per game tick.
void Process();
//! CGame::ShutDownForRestart.
void OnWorldReset();
//! CGenericGameStorage::GenericLoad / GenericSave succeeded for this file.
void OnNativeLoaded(const char* nativePath);
void OnNativeSaved(const char* nativePath);

Gate CurrentGate() noexcept;
bool ActivitiesAllowed() noexcept;
std::uint32_t SessionGeneration() noexcept;
const std::string& LastSessionMessage() noexcept;
bool LegacyDataAvailable();
bool ImportLegacyData(std::string& message);

//! For Living World windows: when activities are not allowed, draws a short window
//! explaining why (same title, so the layout is kept) and returns true.
bool RenderBlockedWindow(const char* title, bool* open);

} // namespace livingworld::runtime
