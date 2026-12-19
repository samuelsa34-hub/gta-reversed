#include "../../source/extensions/LivingWorld/RuntimePolicy.h"
#include "../../source/extensions/LivingWorld/SessionTracker.h"
#include "../../source/extensions/LivingWorld/StreamingRetry.h"
#include <iostream>
#include <string>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while (false)

int main() {
    using namespace livingworld::runtime;
    using namespace livingworld::session;

    // --- Modes and module activation (LW-006) -------------------------------------
    Settings s{};
    auto e = Resolve(s, {}, false);
    CHECK(e.mode == Mode::LivingWorld && e.safe == SafeReason::None && !e.nativeFixes);
    CHECK(e.Enabled(ModuleId::Convoy) && e.Enabled(ModuleId::House) && e.Enabled(ModuleId::Vehicle) && e.Enabled(ModuleId::Garage));
    CHECK(!e.Enabled(ModuleId::World) && !e.Enabled(ModuleId::Director)); // experimental modules off by default

    s.mode = Mode::Experimental;
    e = Resolve(s, {}, false);
    for (const auto& m : Modules) CHECK(e.Enabled(m.id));
    CHECK(e.nativeFixes);

    s.modules[Index(ModuleId::House)] = false;
    s.nativeFixes = false;
    e = Resolve(s, {}, false);
    CHECK(!e.Enabled(ModuleId::House) && e.Enabled(ModuleId::Director) && !e.nativeFixes);

    s = {};
    s.mode = Mode::Original;
    s.modules[Index(ModuleId::Convoy)] = true;
    s.nativeFixes = true;
    e = Resolve(s, {}, false);
    CHECK(e.mode == Mode::Original && !e.AnyModule() && !e.nativeFixes); // original = reference engine

    // Launcher override and safe mode.
    s = {};
    e = Resolve(s, Environment{Mode::Original, false}, false);
    CHECK(e.mode == Mode::Original && !e.AnyModule());
    e = Resolve(s, Environment{Mode::Experimental, true}, false);
    CHECK(e.safe == SafeReason::Requested && e.mode == Mode::Original && !e.AnyModule());
    e = Resolve(s, {}, true);
    CHECK(e.safe == SafeReason::PreviousStartIncomplete && !e.AnyModule());
    s.autoSafeMode = false;
    e = Resolve(s, {}, true);
    CHECK(e.safe == SafeReason::None && e.AnyModule());

    CHECK(ParseMode("experimental") == Mode::Experimental && !ParseMode("Experimental") && !ParseMode(""));
    CHECK(FindModule("vehicle_workshop") == ModuleId::Vehicle && !FindModule("police"));
    for (const auto& m : Modules) CHECK(ParseMode(ModeName(Mode::Original)) && FindModule(m.key) == m.id);

    // --- Simulation gate (LW-003) ---------------------------------------------------
    WorldSnapshot w{true, true, true, false, false, false, false};
    CHECK(Evaluate(w) == Gate::Run);
    auto with = [&](auto mutate) { auto c = w; mutate(c); return Evaluate(c); };
    CHECK(with([](auto& c) { c.modeActive = false; }) == Gate::Disabled);
    CHECK(with([](auto& c) { c.modulesAttached = false; }) == Gate::NoModules);
    CHECK(with([](auto& c) { c.playerExists = false; }) == Gate::NoWorld);     // main menu, before a game
    CHECK(with([](auto& c) { c.menuActive = true; }) == Gate::Menu);
    CHECK(with([](auto& c) { c.paused = true; }) == Gate::Paused);
    CHECK(with([](auto& c) { c.cutscene = true; }) == Gate::Cutscene);
    CHECK(with([](auto& c) { c.loading = true; c.playerExists = false; }) == Gate::Loading);
    CHECK(!GateMessage(Gate::Paused).empty());

    // --- Data per native save (LW-004) ------------------------------------------------
    CHECK(SidecarName("C:\\Users\\cj\\Documents\\GTA San Andreas User Files\\GTASAsf3.b") == "GTASAsf3.b.lw.json");
    CHECK(SidecarName("GTASAsf1.b") == "GTASAsf1.b.lw.json");
    CHECK(SidecarName("saves/../") .empty());
    CHECK(SidecarName("dir/bad name.b").empty());
    CHECK(SidecarName("").empty());
    CHECK(Fnv1a64("") == 0xcbf29ce484222325ull);
    CHECK(Fnv1a64("a") == 0xaf63dc4c8601ec8cull);
    CHECK(Fnv1a64("save A") != Fnv1a64("save B"));
    CHECK(ParseHashHex(HashHex(0x0123456789abcdefull)) == 0x0123456789abcdefull);
    CHECK(!ParseHashHex("xyz") && !ParseHashHex("0123456789ABCDEF"));

    Tracker t{};
    // First game after boot: new game, empty.
    auto start = t.TakeStart();
    CHECK(start && start->kind == StartKind::NewGame && t.Started() && t.Generation() == 1);
    CHECK(!t.TakeStart()); // only once per world
    // Load slot 3: reset, then load succeeded.
    t.OnWorldReset();
    CHECK(!t.Started());
    t.OnNativeLoaded("GTASAsf3.b.lw.json", 42, true);
    start = t.TakeStart();
    CHECK(start && start->kind == StartKind::LoadedSave && start->sidecar == "GTASAsf3.b.lw.json" && start->nativeHash == 42);
    // New game after that: nothing from slot 3 leaks in.
    t.OnWorldReset();
    start = t.TakeStart();
    CHECK(start && start->kind == StartKind::NewGame);
    // A failed load resets the world again: the pending load is forgotten.
    t.OnWorldReset();
    t.OnNativeLoaded("GTASAsf5.b.lw.json", 7, true);
    t.OnWorldReset();
    start = t.TakeStart();
    CHECK(start && start->kind == StartKind::NewGame);

    CHECK(Judge(true, true, 42, true, 42) == SidecarVerdict::Apply);
    CHECK(Judge(false, false, 0, true, 42) == SidecarVerdict::NoSidecar);
    CHECK(Judge(true, true, 41, true, 42) == SidecarVerdict::HashMismatch);   // slot overwritten elsewhere
    CHECK(Judge(true, false, 0, true, 42) == SidecarVerdict::Corrupt);
    CHECK(Judge(true, true, 42, false, 0) == SidecarVerdict::Unverifiable);
    CHECK(!VerdictMessage(SidecarVerdict::HashMismatch).empty());

    // --- LW-023 / LW-025 / LW-030 ----------------------------------------------------
    CHECK(ActionsAllowed(Gate::Run, true, false));
    CHECK(!ActionsAllowed(Gate::Run, true, true));    // original mission running
    CHECK(!ActionsAllowed(Gate::Run, false, false));  // session not started yet
    CHECK(!ActionsAllowed(Gate::Paused, true, false));
    WorldSnapshot boot{};
    CHECK(DetermineStage(boot) == Stage::EngineInitialised);
    boot.loading = true;
    CHECK(DetermineStage(boot) == Stage::WorldLoading);
    WorldSnapshot world{false, false, true, true, false, false, false};
    CHECK(DetermineStage(world) == Stage::WorldLoaded);        // menu open, even in original mode
    world.menuActive = false;
    CHECK(DetermineStage(world) == Stage::SessionPlayable);    // independent of mode and modules
    world.cutscene = true;
    CHECK(DetermineStage(world) == Stage::WorldLoaded);
    CHECK(StageName(Stage::SessionPlayable) == "session_playable");

    // --- LW-022 -----------------------------------------------------------------------
    CHECK(CarryModuleStates(SidecarVerdict::Apply));
    for (auto v : {SidecarVerdict::NoSidecar, SidecarVerdict::HashMismatch, SidecarVerdict::Unverifiable, SidecarVerdict::Corrupt})
        CHECK(!CarryModuleStates(v));
    CHECK(!MustPreserveBeforeOverwrite(false, false, 0));
    CHECK(!MustPreserveBeforeOverwrite(true, true, 1));
    CHECK(MustPreserveBeforeOverwrite(true, true, 2));   // written by a newer version
    CHECK(MustPreserveBeforeOverwrite(true, false, 0));  // unreadable: keep it aside

    // --- LW-026: streaming retry deadline is never extended ------------------------------
    livingworld::StreamingRetry retry{};
    CHECK(!retry.armed && !retry.Expired(0));
    retry.Arm(12, 1'000);
    CHECK(retry.armed && retry.target == 12 && retry.deadline == 11'000);
    for (std::uint32_t now = 1'500; now < 11'000; now += 500) {
        CHECK(!retry.Expired(now));
        retry.Arm(12, now); // every retry re-arms: the deadline stays
        CHECK(retry.deadline == 11'000);
    }
    CHECK(retry.Expired(11'000));
    retry.Clear();
    CHECK(!retry.armed);
    retry.Arm(4, 0xFFFF'F000u);                   // CTimer wraps after ~49 days
    CHECK(!retry.Expired(0xFFFF'FF00u) && !retry.Expired(0x0000'1000u) && retry.Expired(0x0000'2000u));

    std::cout << "runtime policy tests passed\n";
    return 0;
}
