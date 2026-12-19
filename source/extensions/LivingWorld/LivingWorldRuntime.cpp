#include "StdInc.h"

#include "LivingWorldRuntime.h"
#include "EntityReservationsGame.h"
#include "NativeFixes.h"
#include "DebugModules/DebugModule.h"
#include "DebugModules/DebugStateFileIO.h"

#include "CutsceneMgr.h"
#include "GenericGameStorage.h"
#include "Replay.h"

#include <imgui.h>

#include <chrono>
#include <ctime>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <process.h>
#include <string_view>
#include <system_error>

namespace livingworld::runtime {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view LegacyModuleIds[] = {
    "LivingWorldDebugModule", "LivingWorldGarageDebugModule", "LivingWorldWorldDebugModule",
    "LivingWorldDirectorDebugModule", "LivingWorldHouseDebugModule", "LivingWorldVehicleDebugModule",
};

struct State {
    bool started{};
    fs::path root{};
    Settings settings{};
    Effective effective{};
    std::string nonce{};
    ModuleHost* host{};
    session::Tracker tracker{};
    Gate gate{Gate::NoModules};
    bool wasOnMission{};
    bool startMarkerCleared{};
    std::string lastMessage{"no game started yet"};
    std::optional<json> hostSnapshot{}; // modules' state kept across an ImGui re-initialisation
    json carriedModules = json::object(); // LW-022: states of this save, incl. disabled/unknown modules
    Stage stage{Stage::EngineInitialised};
    std::uint32_t cancelRetryUntil{};     // LW-027: retry refused task hand-backs until then
};

State& S() {
    static State s{};
    return s;
}

std::string UtcNow() {
    const auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm{};
    gmtime_s(&tm, &t);
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

std::optional<std::string> ReadFile(const fs::path& path, std::size_t maxBytes = 16u * 1024u * 1024u) {
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec || size > maxBytes) return std::nullopt;
    std::ifstream in{path, std::ios::binary};
    if (!in) return std::nullopt;
    std::string data{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
    if (in.bad() || data.size() != size) return std::nullopt;
    return data;
}

bool WriteJson(const fs::path& path, const json& value, std::string& error) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    return debugstate::AtomicWriteWithBackup(path, value.dump(2), error);
}

void WriteSessionFile(std::string_view state) {
    auto& s = S();
    json modules = json::object();
    for (const auto& m : Modules) modules[std::string{m.key}] = s.effective.Enabled(m.id);
    const json session{
        {"format", 1},
        {"engine", "gta-reversed living-world"},
        {"nonce", s.nonce},
        {"pid", static_cast<std::int64_t>(_getpid())},
        {"mode", std::string{ModeName(s.effective.mode)}},
        {"safe_mode", s.effective.safe == SafeReason::None ? "off"
                     : s.effective.safe == SafeReason::Requested ? "requested" : "automatic"},
        {"native_fixes", s.effective.nativeFixes},
        {"modules", modules},
        {"state", std::string{state}},
        {"stage", std::string{StageName(s.stage)}},
        {"updated_utc", UtcNow()},
    };
    std::string error;
    if (!WriteJson(s.root / "session.json", session, error)) {
        NOTSA_LOG_ERR("Living World: cannot write session.json: {}", error);
    }
}

Settings ParseSettings(const json& j) {
    Settings out{};
    if (const auto it = j.find("mode"); it != j.end() && it->is_string()) {
        if (const auto mode = ParseMode(it->get<std::string>())) out.mode = *mode;
    }
    if (const auto it = j.find("modules"); it != j.end() && it->is_object()) {
        for (const auto& [key, value] : it->items()) {
            if (const auto id = FindModule(key); id && value.is_boolean()) out.modules[Index(*id)] = value.get<bool>();
        }
    }
    if (const auto it = j.find("native_fixes"); it != j.end() && it->is_boolean()) out.nativeFixes = it->get<bool>();
    if (const auto it = j.find("auto_safe_mode"); it != j.end() && it->is_boolean()) out.autoSafeMode = it->get<bool>();
    return out;
}

json SettingsJson(const Settings& settings) {
    json modules = json::object();
    for (const auto& m : Modules) {
        if (const auto& v = settings.modules[Index(m.id)]) modules[std::string{m.key}] = *v;
    }
    json out{{"format", 1}, {"mode", std::string{ModeName(settings.mode)}}, {"modules", modules},
             {"auto_safe_mode", settings.autoSafeMode}};
    if (settings.nativeFixes) out["native_fixes"] = *settings.nativeFixes;
    return out;
}

std::optional<std::uint64_t> HashNativeFile(const char* path) {
    if (!path || !*path) return std::nullopt;
    const auto data = ReadFile(fs::path{path}, 64u * 1024u * 1024u);
    if (!data) return std::nullopt;
    return session::Fnv1a64(*data);
}

void CopyLegacyDataOnce() {
    auto& s = S();
    const auto target = s.root / "legacy" / "DebugModules-living-world.json";
    std::error_code ec;
    if (fs::exists(target, ec)) return;
    const auto text = ReadFile(fs::path{"DebugModules.json"});
    if (!text) return;
    try {
        const auto all = json::parse(*text);
        if (!all.is_object()) return;
        json modules = json::object();
        for (const auto id : LegacyModuleIds) {
            if (const auto it = all.find(std::string{id}); it != all.end()) modules[std::string{id}] = *it;
        }
        if (modules.empty()) return;
        std::string error;
        // A copy: DebugModules.json itself is left untouched (unknown keys are preserved there).
        if (WriteJson(target, json{{"format", 1}, {"source", "DebugModules.json"}, {"copied_utc", UtcNow()},
                                   {"modules", modules}}, error)) {
            NOTSA_LOG_INFO("Living World: pre-v0.4 data copied to {} (import it from the Runtime window)", target.string());
        } else {
            NOTSA_LOG_ERR("Living World: cannot copy legacy data: {}", error);
        }
    } catch (const json::exception& e) {
        NOTSA_LOG_WARN("Living World: DebugModules.json unreadable, no legacy data copied: {}", e.what());
    }
}

void ApplyModuleStates(const json& modules) {
    auto& s = S();
    if (!s.host || !modules.is_object()) return;
    s.host->ForEachLivingWorldModule([&](DebugModule& module) {
        const auto id = module.GetID();
        if (id.empty()) return;
        const auto it = modules.find(std::string{id});
        if (it == modules.end()) return;
        try {
            module.Deserialize(*it);
            module.OnDeserialized();
        } catch (const json::exception& e) {
            NOTSA_LOG_ERR("Living World: module {} state rejected: {}", id, e.what());
        }
    });
}

json CollectModuleStates() {
    auto& s = S();
    json modules = json::object();
    if (!s.host) return modules;
    s.host->ForEachLivingWorldModule([&](DebugModule& module) {
        const auto id = module.GetID();
        if (id.empty()) return;
        try {
            modules[std::string{id}] = module.Serialize();
        } catch (const json::exception& e) {
            NOTSA_LOG_ERR("Living World: module {} could not be saved: {}", id, e.what());
        }
    });
    return modules;
}

void ReleaseAllModuleReservations() {
    using reservation::Owner;
    for (auto owner : {Owner::Convoy, Owner::Chauffeur, Owner::Garage, Owner::Workshop, Owner::Guests, Owner::House, Owner::Director}) {
        reservation::ReleaseOwner(owner);
    }
}

void StartSession(const session::StartRequest& request) {
    auto& s = S();
    ReleaseAllModuleReservations();
    s.host->RecreateLivingWorldModules();
    s.carriedModules = json::object();
    if (request.kind == session::StartKind::NewGame) {
        s.lastMessage = "new game: Living World starts empty";
    } else {
        const auto path = s.root / "saves" / request.sidecar;
        std::error_code ec;
        const bool exists = !request.sidecar.empty() && fs::exists(path, ec);
        bool valid = false;
        std::uint64_t savedHash = 0;
        json modules;
        if (exists) {
            if (const auto text = ReadFile(path)) {
                try {
                    const auto j = json::parse(*text);
                    const auto hash = j.value("native_hash", std::string{});
                    if (j.value("format", 0) == 1 && j.contains("modules") && j["modules"].is_object()) {
                        if (const auto parsed = session::ParseHashHex(hash)) {
                            savedHash = *parsed;
                            modules = j["modules"];
                            valid = true;
                        }
                    }
                } catch (const json::exception&) {}
            }
        }
        const auto verdict = session::Judge(exists, valid, savedHash, request.hashKnown, request.nativeHash);
        if (verdict == session::SidecarVerdict::Apply) ApplyModuleStates(modules);
        if (session::CarryModuleStates(verdict)) s.carriedModules = modules; // LW-022
        s.lastMessage = std::string{session::VerdictMessage(verdict)};
    }
    NOTSA_LOG_INFO("Living World session {}: {}", s.tracker.Generation(), s.lastMessage);
    if (!s.startMarkerCleared) {
        std::error_code ec;
        fs::remove(s.root / "start.marker", ec);
        s.startMarkerCleared = true;
        WriteSessionFile("session_started");
    }
}

WorldSnapshot Snapshot() {
    auto& s = S();
    WorldSnapshot w{};
    w.modeActive = s.effective.mode != Mode::Original && s.effective.AnyModule();
    w.modulesAttached = s.host != nullptr;
    w.loading = CGenericGameStorage::ms_bLoading || FrontEndMenuManager.m_bLoadingData;
    w.playerExists = FindPlayerPed() != nullptr;
    w.menuActive = FrontEndMenuManager.m_bMenuActive;
    w.paused = CTimer::GetIsPaused();
    w.cutscene = CCutsceneMgr::IsRunning() || CReplay::Mode == MODE_PLAYBACK;
    w.mission = CTheScripts::IsPlayerOnAMission();
    return w;
}

} // namespace

void Startup() {
    auto& s = S();
    if (s.started) {
        return;
    }
    s.started = true;
    std::error_code ec;
    s.root = fs::absolute(fs::path{"LivingWorld"}, ec);
    if (ec) s.root = fs::path{"LivingWorld"};
    fs::create_directories(s.root, ec);

    if (const auto text = ReadFile(s.root / "config.json")) {
        try {
            s.settings = ParseSettings(json::parse(*text));
        } catch (const json::exception& e) {
            NOTSA_LOG_ERR("Living World: invalid LivingWorld/config.json, defaults used (file kept): {}", e.what());
        }
    }
    Environment env{};
    if (const char* mode = std::getenv("LW_MODE")) env.mode = ParseMode(mode);
    if (const char* safe = std::getenv("LW_SAFE_MODE")) env.safeMode = std::string_view{safe} == "1";
    if (const char* nonce = std::getenv("LW_SESSION_NONCE")) s.nonce = std::string{nonce}.substr(0, 128);

    const bool previousIncomplete = fs::exists(s.root / "start.marker", ec);
    s.effective = Resolve(s.settings, env, previousIncomplete);
    nativefix::SetAll(s.effective.nativeFixes);
    {
        std::ofstream marker{s.root / "start.marker", std::ios::binary | std::ios::trunc};
        marker << _getpid() << ' ' << UtcNow() << '\n';
    }
    WriteSessionFile("initialised");
    CopyLegacyDataOnce();

    NOTSA_LOG_INFO("Living World runtime: mode={} safe={} native_fixes={}",
                   ModeName(s.effective.mode), static_cast<int>(s.effective.safe), s.effective.nativeFixes);
    for (const auto& m : Modules) {
        NOTSA_LOG_INFO("Living World module {}: {}", m.key, s.effective.Enabled(m.id) ? "enabled" : "disabled");
    }
}

const Effective& Current() noexcept { return S().effective; }
const Settings& LoadedSettings() noexcept { return S().settings; }
fs::path DataDir() { return S().root; }

bool SaveSettings(const Settings& settings, std::string& error) {
    if (!WriteJson(S().root / "config.json", SettingsJson(settings), error)) return false;
    S().settings = settings;
    return true;
}

void Attach(ModuleHost* host) {
    auto& s = S();
    s.host = host;
    // ImGui re-initialisation recreated the modules mid-game: restore their state.
    if (s.host && s.tracker.Started() && s.hostSnapshot) {
        ApplyModuleStates(*s.hostSnapshot);
    }
    s.hostSnapshot.reset();
}

void Detach(ModuleHost* host) {
    auto& s = S();
    if (s.host != host) return;
    if (s.tracker.Started()) s.hostSnapshot = CollectModuleStates();
    ReleaseAllModuleReservations();
    s.host = nullptr;
}

void OnCleanShutdown() {
    auto& s = S();
    std::error_code ec;
    fs::remove(s.root / "start.marker", ec);
}

void Process() {
    ZoneScoped;
    auto& s = S();
    if (!s.started) {
        return;
    }
    const auto snapshot = Snapshot();
    // LW-030: engine initialised / world loading / world loaded / session playable.
    if (const auto stage = DetermineStage(snapshot); stage != s.stage) {
        s.stage = stage;
        WriteSessionFile(s.tracker.Started() ? "session_started" : "initialised");
    }
    if (!s.host) {
        s.gate = Gate::NoModules;
        return;
    }
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    // LW-024/LW-027: forget finished tasks every tick and end their task leases, so that
    // a recorded task can only match the very task Living World issued.
    reservation::SweepIssuedTasks();

    // LW-023: an original mission just started: hand back only what Living World still
    // drives. Refused hand-backs are retried every tick for up to 5 s.
    const bool onMission = snapshot.mission;
    if (onMission && !s.wasOnMission && s.tracker.Started()) {
        s.cancelRetryUntil = now + 5'000u;
    }
    if (onMission && s.cancelRetryUntil && reservation::IssuedTasks().Count() != 0) {
        const auto r = reservation::CancelIssuedTasks();
        if (r.aborted) NOTSA_LOG_INFO("Living World: {} task(s) it had issued were handed back for an original mission", r.aborted);
        if (r.refused && static_cast<std::int32_t>(now - s.cancelRetryUntil) >= 0) {
            NOTSA_LOG_WARN("Living World: {} task(s) refused to stop for an original mission", r.refused);
            s.cancelRetryUntil = 0;
        } else if (!r.refused) {
            s.cancelRetryUntil = 0;
        }
    }
    if (!onMission) s.cancelRetryUntil = 0;
    s.wasOnMission = onMission;

    s.gate = Evaluate(snapshot);
    if (s.gate != Gate::Run) {
        return;
    }
    if (auto request = s.tracker.TakeStart()) {
        StartSession(*request);
    }
    s.host->ForEachLivingWorldModule([](DebugModule& module) {
        ZoneScopedN("LivingWorld::Simulate");
        const auto id = module.GetID();
        ZoneText(id.data(), id.size());
        module.Simulate();
    });
}

void OnWorldReset() {
    auto& s = S();
    // Entities still exist at this point: release reservations before the world is torn down.
    reservation::ResetAll();
    s.tracker.OnWorldReset();
    s.carriedModules = json::object();
    s.wasOnMission = false;
}

void OnNativeLoaded(const char* nativePath) {
    const auto hash = HashNativeFile(nativePath);
    S().tracker.OnNativeLoaded(session::SidecarName(nativePath ? nativePath : ""), hash.value_or(0), hash.has_value());
}

void OnNativeSaved(const char* nativePath) {
    auto& s = S();
    if (!s.host || !s.tracker.Started() || s.effective.mode == Mode::Original) return;
    const auto name = session::SidecarName(nativePath ? nativePath : "");
    const auto hash = HashNativeFile(nativePath);
    if (name.empty() || !hash) {
        NOTSA_LOG_ERR("Living World: native save not readable, Living World data not saved");
        s.lastMessage = "native save could not be read back: Living World data NOT saved";
        return;
    }
    // LW-022: keep the states of modules disabled in this run or unknown to this version.
    json modules = s.carriedModules.is_object() ? s.carriedModules : json::object();
    const json active = CollectModuleStates();
    for (const auto& [id, state] : active.items()) modules[id] = state;
    const auto target = s.root / "saves" / name;
    // A companion file of another format (newer version) or unreadable is moved aside, never lost.
    {
        std::error_code ec;
        const bool exists = fs::exists(target, ec);
        bool parsed = false;
        int format = 0;
        if (exists) {
            if (const auto text = ReadFile(target)) {
                try { format = json::parse(*text).value("format", 0); parsed = true; } catch (const json::exception&) {}
            }
        }
        if (session::MustPreserveBeforeOverwrite(exists, parsed, format)) {
            auto aside = target;
            aside += ".format" + std::to_string(format) + "-" + std::to_string(std::time(nullptr)) + ".kept";
            fs::rename(target, aside, ec);
            NOTSA_LOG_WARN("Living World: kept {} aside as {}", target.string(), aside.string());
        }
    }
    const json sidecar{
        {"format", session::SidecarFormat},
        {"native_save", name.substr(0, name.size() - std::string_view{".lw.json"}.size())},
        {"native_hash", session::HashHex(*hash)},
        {"saved_utc", UtcNow()},
        {"mode", std::string{ModeName(s.effective.mode)}},
        {"modules", modules},
    };
    std::string error;
    if (WriteJson(target, sidecar, error)) {
        s.carriedModules = modules;
        s.lastMessage = "Living World data saved with " + std::string{sidecar["native_save"].get<std::string>()};
    } else {
        s.lastMessage = "Living World data NOT saved: " + error;
        NOTSA_LOG_ERR("Living World: {}", s.lastMessage);
    }
}

Gate CurrentGate() noexcept { return S().gate; }
bool ActivitiesAllowed() noexcept {
    // LW-025: evaluated live for every action, not from the last tick.
    auto& s = S();
    if (!s.started || !s.host) return false;
    const auto snapshot = Snapshot();
    return ActionsAllowed(Evaluate(snapshot), s.tracker.Started(), snapshot.mission);
}
std::uint32_t SessionGeneration() noexcept { return S().tracker.Generation(); }
const std::string& LastSessionMessage() noexcept { return S().lastMessage; }

bool LegacyDataAvailable() {
    std::error_code ec;
    return fs::exists(S().root / "legacy" / "DebugModules-living-world.json", ec);
}

bool ImportLegacyData(std::string& message) {
    auto& s = S();
    if (!ActivitiesAllowed() || !s.host) {
        message = "Load or start a game first.";
        return false;
    }
    const auto text = ReadFile(s.root / "legacy" / "DebugModules-living-world.json");
    if (!text) {
        message = "No legacy data file.";
        return false;
    }
    try {
        const auto j = json::parse(*text);
        ApplyModuleStates(j.at("modules"));
    } catch (const json::exception& e) {
        message = std::string{"Legacy data unreadable: "} + e.what();
        return false;
    }
    message = "Legacy Living World data imported into this game. Save the game to keep it.";
    return true;
}

bool RenderBlockedWindow(const char* title, bool* open) {
    if (ActivitiesAllowed()) {
        return false;
    }
    ImGui::SetNextWindowSize({420.f, 120.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(title, open)) {
        const auto snapshot = Snapshot();
        const auto gate = Evaluate(snapshot);
        const auto reason = gate != Gate::Run ? GateMessage(gate)
            : snapshot.mission ? std::string_view{"an original mission is running"}
            : std::string_view{"the game session is starting"};
        ImGui::TextWrapped("Living World is paused: %.*s.", static_cast<int>(reason.size()), reason.data());
        ImGui::TextWrapped("Actions resume automatically in a running game.");
    }
    ImGui::End();
    return true;
}

} // namespace livingworld::runtime
