#pragma once

// Living World runtime policy: modes, per-module activation, safe mode and the
// simulation gate. Pure logic (no game or JSON types) so it is unit-tested.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace livingworld::runtime {

enum class Mode : std::uint8_t {
    Original,     //!< reference engine: no Living World module, no native fix
    LivingWorld,  //!< stable modules; native fixes off unless configured
    Experimental, //!< every module and the opt-in native fixes
};

enum class ModuleId : std::uint8_t { Convoy, Garage, World, Director, House, Vehicle, Count };
inline constexpr std::size_t ModuleCount = static_cast<std::size_t>(ModuleId::Count);

struct ModuleInfo {
    ModuleId id;
    std::string_view key;   //!< name in LivingWorld/config.json
    bool experimental;      //!< enabled by default only in Experimental mode
};

inline constexpr std::array<ModuleInfo, ModuleCount> Modules{{
    {ModuleId::Convoy, "convoy", false},
    {ModuleId::Garage, "garage", false},
    {ModuleId::World, "world", true},
    {ModuleId::Director, "director", true},
    {ModuleId::House, "house", false},
    {ModuleId::Vehicle, "vehicle_workshop", false},
}};

constexpr std::size_t Index(ModuleId id) noexcept { return static_cast<std::size_t>(id); }

constexpr std::optional<ModuleId> FindModule(std::string_view key) noexcept {
    for (const auto& m : Modules) if (m.key == key) return m.id;
    return std::nullopt;
}

constexpr std::optional<Mode> ParseMode(std::string_view text) noexcept {
    if (text == "original") return Mode::Original;
    if (text == "living_world") return Mode::LivingWorld;
    if (text == "experimental") return Mode::Experimental;
    return std::nullopt;
}

constexpr std::string_view ModeName(Mode mode) noexcept {
    switch (mode) {
    case Mode::Original: return "original";
    case Mode::LivingWorld: return "living_world";
    case Mode::Experimental: return "experimental";
    }
    return "living_world";
}

//! What LivingWorld/config.json asks for (missing keys = defaults).
struct Settings {
    Mode mode{Mode::LivingWorld};
    std::array<std::optional<bool>, ModuleCount> modules{};
    std::optional<bool> nativeFixes{};
    bool autoSafeMode{true};
};

//! What the launcher asks for this run (environment variables).
struct Environment {
    std::optional<Mode> mode{};   //!< LW_MODE
    bool safeMode{};              //!< LW_SAFE_MODE=1
};

enum class SafeReason : std::uint8_t { None, Requested, PreviousStartIncomplete };

struct Effective {
    Mode mode{Mode::LivingWorld};
    std::array<bool, ModuleCount> enabled{};
    bool nativeFixes{};
    SafeReason safe{SafeReason::None};

    constexpr bool Enabled(ModuleId id) const noexcept { return enabled[Index(id)]; }
    constexpr bool AnyModule() const noexcept {
        for (bool e : enabled) if (e) return true;
        return false;
    }
};

//! previousStartIncomplete: the start-up marker of the previous run was still there
//! (the game never reached a playable session and did not shut down cleanly).
constexpr Effective Resolve(const Settings& settings, const Environment& env, bool previousStartIncomplete) noexcept {
    Effective out{};
    if (env.safeMode) out.safe = SafeReason::Requested;
    else if (settings.autoSafeMode && previousStartIncomplete) out.safe = SafeReason::PreviousStartIncomplete;
    out.mode = out.safe != SafeReason::None ? Mode::Original : env.mode.value_or(settings.mode);
    if (out.mode == Mode::Original) {
        return out; // nothing enabled, reference native behaviour
    }
    const bool experimental = out.mode == Mode::Experimental;
    for (const auto& m : Modules) {
        const auto& wanted = settings.modules[Index(m.id)];
        out.enabled[Index(m.id)] = wanted.value_or(experimental || !m.experimental);
    }
    out.nativeFixes = settings.nativeFixes.value_or(experimental);
    return out;
}

//! Why Living World may not simulate this frame.
enum class Gate : std::uint8_t { Run, Disabled, NoModules, NoWorld, Menu, Paused, Cutscene, Loading };

struct WorldSnapshot {
    bool modeActive{};      //!< mode != Original
    bool modulesAttached{};
    bool playerExists{};
    bool menuActive{};
    bool paused{};
    bool cutscene{};
    bool loading{};
    bool mission{};         //!< an original mission is running (does not stop Simulate)
};

constexpr Gate Evaluate(const WorldSnapshot& w) noexcept {
    if (!w.modeActive) return Gate::Disabled;
    if (!w.modulesAttached) return Gate::NoModules;
    if (w.loading) return Gate::Loading;
    if (!w.playerExists) return Gate::NoWorld;
    if (w.menuActive) return Gate::Menu;
    if (w.paused) return Gate::Paused;
    if (w.cutscene) return Gate::Cutscene;
    return Gate::Run;
}

//! LW-023/LW-025: player-triggered Living World actions are allowed only in a running,
//! started session and never during an original mission. Simulate() keeps running during
//! missions so that modules can hand their entities back.
constexpr bool ActionsAllowed(Gate gate, bool sessionStarted, bool onMission) noexcept {
    return gate == Gate::Run && sessionStarted && !onMission;
}

//! LW-030: where the game is, independently of the Living World mode.
enum class Stage : std::uint8_t {
    EngineInitialised, //!< engine and runtime up, no game world (main menu, boot)
    WorldLoading,      //!< a game is being loaded or created
    WorldLoaded,       //!< a world exists but is not playable now (menu, pause, cutscene)
    SessionPlayable,   //!< the player is in control of a running world
};

constexpr Stage DetermineStage(WorldSnapshot w) noexcept {
    if (w.loading) return Stage::WorldLoading;
    if (!w.playerExists) return Stage::EngineInitialised;
    w.modeActive = true;
    w.modulesAttached = true;
    return Evaluate(w) == Gate::Run ? Stage::SessionPlayable : Stage::WorldLoaded;
}

constexpr std::string_view StageName(Stage stage) noexcept {
    switch (stage) {
    case Stage::EngineInitialised: return "engine_initialised";
    case Stage::WorldLoading: return "world_loading";
    case Stage::WorldLoaded: return "world_loaded";
    case Stage::SessionPlayable: return "session_playable";
    }
    return "engine_initialised";
}

constexpr std::string_view GateMessage(Gate gate) noexcept {
    switch (gate) {
    case Gate::Run: return "running";
    case Gate::Disabled: return "Living World is disabled (original mode or safe mode)";
    case Gate::NoModules: return "Living World modules are not available";
    case Gate::NoWorld: return "no game world is loaded";
    case Gate::Menu: return "the game menu is open";
    case Gate::Paused: return "the game is paused";
    case Gate::Cutscene: return "a cutscene is playing";
    case Gate::Loading: return "a game is loading";
    }
    return "unavailable";
}

} // namespace livingworld::runtime
