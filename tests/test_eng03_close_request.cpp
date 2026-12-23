// Regression test for ENG-03 — WM close button ("X") must route through the
// same graceful engine shutdown as the menu-Quit action, not GTK's default
// close.
//
// Covers docs/todo/ENG-03-orphaned-engine-on-crash-or-wm-close.md's
// acceptance criterion for the close-request handler:
//   * the first signal_close_request veto's the close and kicks off
//     controller_.stopEngine(...) (observed via EngineController's real
//     state transitions: Idle -> Stopping -> NotStarted) instead of letting
//     GTK close the window immediately;
//   * the close only actually happens once that async stop completes;
//   * a second signal_close_request while the first is still in flight is a
//     no-op (dedup via closeInFlight_ + stopEngine()'s own Stopping-state
//     completion chaining) — it must not double-send END/force_exit or fire
//     a second close.
//   * ENG-02 non-regression: the close path must never touch MatchConfig's
//     "Engine plays" setting — only revertEnginePlaysToOff() (wired to
//     manual-intervention paths, not this one) may change it.
//
// ENG-10 adds the other half: with no engine to wait for, that first close
// request has to close the window itself.
//
// Links gtkmm; self-skips with no display server (main() lives in
// test_ui07_pv_view_rows.cpp and probes gtk_init_check()).

#include "vendor/doctest.h"

#include <gtkmm.h>
#include <giomm.h>

#include "main_window.h"
#include "model/config.h"
#include "model/settings_storage.h"
#include "session_files.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// Test-only accessor — MainWindow declares `friend struct RanlsEng03Probe`.
struct RanlsEng03Probe {
    MainWindow &w;
    GameState        &gs()   { return w.gameState_; }
    EngineProcess    &eng()  { return w.engine_; }
    EngineController &ctrl() { return w.controller_; }
    bool closeInFlight() const { return w.closeInFlight_; }
    // Drive the real signal_close_request handler exactly as GTK would when
    // the WM "X" is clicked, without a live WM. Glib::SignalProxy has no
    // emit() of its own — go through the underlying GObject signal
    // ("close-request", declared in GtkWindowClass) via g_signal_emit_by_name,
    // which invokes every connected handler (our lambda included) and
    // returns the accumulated gboolean result.
    bool emitCloseRequest() {
        gboolean result = FALSE;
        g_signal_emit_by_name(w.gobj(), "close-request", &result);
        return result;
    }
    void start(const std::string &path, const std::string &arguments = {})
    {
        EngineConfig ec = gs().engineConfig();
        ec.enginePath = path;
        ec.engineArguments = arguments;
        gs().setEngineConfig(ec);
        ctrl().startEngine();
    }
};

namespace {

bool gtkReady() { return gtk_init_check(); }

bool pumpUntil(const std::function<bool()> &done, int timeoutMs = 3000)
{
    auto *ctx = g_main_context_default();
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!done()) {
        g_main_context_iteration(ctx, FALSE);
        if (std::chrono::steady_clock::now() >= deadline) return false;
        g_usleep(1000);
    }
    return true;
}

// Stand-in "engine": mock_engine stays alive reading stdin until EOF/"END".
constexpr const char *kFakeEngine = MOCK_ENGINE_PATH; // PORT-03: portable cat-like stand-in

}  // namespace

TEST_CASE("ENG-03: WM close request routes through stopEngine and only closes on completion")
{
    if (!gtkReady()) return;

    std::remove(SettingsStorage::settingsFilePath().string().c_str());

    MainWindow window;
    RanlsEng03Probe p{window};

    EngineConfig ec = p.gs().engineConfig();
    ec.enginePath = kFakeEngine;
    p.gs().setEngineConfig(ec);

    p.ctrl().startEngine();
    REQUIRE(p.ctrl().engineState() == EngineController::EngineState::Idle);
    REQUIRE(p.eng().isRunning());

    // ENG-02 non-regression: record "Engine plays" before the close path
    // runs and assert it is untouched afterward — the close callback must
    // call close(), never onStopAnalysis()/revertEnginePlaysToOff().
    MatchConfig mc = p.gs().matchConfig();
    mc.enginePlays = EnginePlaysSide::Black;
    p.gs().setMatchConfig(mc);
    const EnginePlaysSide enginePlaysBefore = p.gs().matchConfig().enginePlays;

    std::vector<EngineController::EngineState> transitions;
    p.ctrl().signal_state_changed.connect(
        [&](EngineController::EngineState s) { transitions.push_back(s); });

    // First close request: must veto the close (return true) and kick off
    // the async stop — NOT close the window immediately.
    CHECK_FALSE(p.closeInFlight());
    bool vetoed = p.emitCloseRequest();
    CHECK(vetoed);
    CHECK(p.closeInFlight());

    // A second close request arriving while the stop is still in flight
    // (e.g. the user clicks X twice) must be inert: no extra state
    // transitions, no early close.
    bool secondVetoed = p.emitCloseRequest();
    CHECK(secondVetoed); // ENG-06: closing now would kill the engine mid-stop.

    // The stop must actually be progressing (Stopping), then settle.
    REQUIRE(pumpUntil([&] { return p.ctrl().engineState() == EngineController::EngineState::NotStarted; }));

    // Real transitions observed on the engine: Stopping then NotStarted —
    // this is stopEngine()'s real async path, not a synchronous shortcut.
    CHECK(std::find(transitions.begin(), transitions.end(),
                     EngineController::EngineState::Stopping) != transitions.end());
    CHECK(std::find(transitions.begin(), transitions.end(),
                     EngineController::EngineState::NotStarted) != transitions.end());

    // ENG-02 non-regression: MatchConfig's "Engine plays" side is untouched
    // by the whole close path.
    CHECK(p.gs().matchConfig().enginePlays == enginePlaysBefore);

    std::remove(SettingsStorage::settingsFilePath().string().c_str());
}

TEST_CASE("ENG-06: clicking close twice still waits for the database save")
{
    if (!gtkReady()) return;

    std::remove(SettingsStorage::settingsFilePath().string().c_str());
    session_test::Files files;
    const auto record = files.dir / "read.log";

    MainWindow window;
    RanlsEng03Probe p{window};
    EngineConfig ec = p.gs().engineConfig();
    ec.enginePath = SESSION_PEER_PATH;
    ec.engineArguments = "db '" + session_test::utf8(record) + "' save=500";
    p.gs().setEngineConfig(ec);

    p.ctrl().startEngine();
    pumpUntil([] { return false; }, 100);
    p.ctrl().database(DatabaseOperation::Select, {}, "trial.db");

    CHECK(p.emitCloseRequest());
    CHECK(p.emitCloseRequest());
    REQUIRE(pumpUntil([&] { return p.ctrl().engineState() == EngineController::EngineState::NotStarted; }));
    pumpUntil([] { return false; }, 100);

    std::ifstream in(record);
    std::string all;
    for (std::string line; std::getline(in, line);) all += line + "\n";
    CHECK(all.find("YXSAVEDATABASE\nABOUT\nEND\n") != std::string::npos);

    std::remove(SettingsStorage::settingsFilePath().string().c_str());
}

// ── ENG-10 ──────────────────────────────────────────────────────────────────
// These cases show the window and call close() on it, as the X in the title bar
// does. emitCloseRequest() cannot see the bug: it goes around the guard in GTK
// that ignores a close() made while a close request is still being handled. A
// window that was never shown ignores close() altogether.
namespace {

// Closing a shown window saves its layout next to this program, and UIR-03
// expects to find none. Declare this before the window.
struct CleanSettings {
    const std::filesystem::path settings = SettingsStorage::settingsFilePath();
    const std::filesystem::path layout = settings.parent_path() / "rapfi-gui.ui";

    CleanSettings() { wipe(); }
    ~CleanSettings() { wipe(); }
    void wipe() const
    {
        std::error_code ignored;
        std::filesystem::remove(settings, ignored);
        std::filesystem::remove(layout, ignored);
    }
};

bool show(MainWindow &window)
{
    window.present();
    return pumpUntil([&] { return window.get_mapped(); });
}

}  // namespace

TEST_CASE("ENG-10: one close request closes the window when no engine is running")
{
    if (!gtkReady()) return;

    using State = EngineController::EngineState;
    const CleanSettings clean;
    MainWindow window;
    RanlsEng03Probe p{window};

    SUBCASE("it was never started") {}
    SUBCASE("it was stopped")
    {
        p.start(kFakeEngine);
        REQUIRE(p.ctrl().engineState() == State::Idle);
        p.ctrl().stopEngine();
        REQUIRE(pumpUntil([&] { return p.ctrl().engineState() == State::NotStarted; }));
    }
    SUBCASE("it crashed")
    {
        p.start(SESSION_PEER_PATH, "exit 3");
        REQUIRE(pumpUntil([&] { return p.ctrl().engineState() == State::Crashed; }));
    }

    REQUIRE(show(window));
    window.close();
    CHECK(pumpUntil([&] { return !window.get_mapped(); }, 1000));
}

TEST_CASE("ENG-10: a shown window stays open until the engine has saved, then closes")
{
    if (!gtkReady()) return;

    using State = EngineController::EngineState;
    const CleanSettings clean;
    session_test::Files files;
    const auto record = files.dir / "read.log";
    bool openAtExit = false;

    MainWindow window;
    RanlsEng03Probe p{window};
    p.start(SESSION_PEER_PATH, "db '" + session_test::utf8(record) + "' save=500");
    REQUIRE(show(window));
    pumpUntil([] { return false; }, 100);
    p.ctrl().database(DatabaseOperation::Select, {}, "trial.db");
    p.ctrl().signal_state_changed.connect([&](State state) {
        if (state == State::NotStarted) openAtExit = window.get_mapped();
    });

    window.close();
    CHECK(window.get_mapped());
    window.close(); // an impatient second click
    CHECK(window.get_mapped());

    // The limit is long because this includes the first drawing of the window.
    // Without a graphics card, that alone takes seconds on a busy machine.
    CHECK(pumpUntil([&] { return !window.get_mapped(); }, 30000));
    CHECK(openAtExit);

    std::ifstream in(record);
    const std::string all((std::istreambuf_iterator<char>(in)), {});
    CHECK(all.find("YXSAVEDATABASE\nABOUT\nEND\n") != std::string::npos);
}

TEST_CASE("ENG-08: a reload asked for while the window is closing does not start the engine")
{
    if (!gtkReady()) return;

    using State = EngineController::EngineState;
    const CleanSettings clean;
    MainWindow window;
    RanlsEng03Probe p{window};
    p.start(kFakeEngine);
    REQUIRE(p.ctrl().engineState() == State::Idle);
    int starts = 0;
    p.ctrl().signal_state_changed.connect([&](State state) { starts += state == State::Starting; });
    CHECK(p.emitCloseRequest());
    p.ctrl().reloadEngine(); // such as !engine reload
    REQUIRE(pumpUntil([&] { return p.ctrl().engineState() == State::NotStarted || starts; }));
    pumpUntil([] { return false; }, 100);
    CHECK(starts == 0);
    CHECK_FALSE(p.eng().isRunning());
}
