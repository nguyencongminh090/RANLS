// ENG-06: stop, window close and reload deliver accepted database edits and a
// save before END, within bounded deadlines, and say what was not confirmed.
#include "vendor/doctest.h"
#include "engine/engine_controller.h"
#include "session_files.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace {
using namespace std::chrono_literals;
using enum DatabaseOperation;

template<class Predicate>
bool pump(Predicate done, std::chrono::milliseconds limit = 5s)
{
    const auto end = std::chrono::steady_clock::now() + limit;
    while (!done()) {
        if (std::chrono::steady_clock::now() > end) return false;
        if (!g_main_context_iteration(nullptr, false)) g_usleep(1000);
    }
    return true;
}

struct Shutdown {
    session_test::Files files;
    std::vector<std::string> errors;
    std::vector<Coord> played;
    std::vector<EngineController::EngineState> states;
    GameState game{15};
    EngineProcess proc;
    EngineController ctrl{game, proc};
    int completions = 0;

    explicit Shutdown(const std::string &options = {}, const std::string &profile = {})
    {
        EngineConfig cfg;
        cfg.enginePath = SESSION_PEER_PATH;
        cfg.engineArguments = "db '" + session_test::utf8(record()) + "' " + options;
        cfg.protocolProfilePath = profile;
        game.setEngineConfig(cfg);
        ctrl.signal_engine_move.connect([this](Coord c) { played.push_back(c); });
        ctrl.signal_state_changed.connect([this](auto state) { states.push_back(state); });
        ctrl.signal_engine_output.connect([this](auto type, auto line) {
            if (type == "Error") errors.push_back(line);
        });
    }

    std::filesystem::path record() const { return files.dir / "read.log"; }

    std::vector<std::string> lines() const
    {
        std::ifstream in(record());
        std::vector<std::string> out;
        for (std::string line; std::getline(in, line);) out.push_back(line);
        return out;
    }

    // Start, wait for the banner, and leave a search running.
    void search()
    {
        ctrl.startEngine();
        pump([] { return false; }, 100ms);
        ctrl.analyze();
        REQUIRE(game.isAnalyzing());
    }

    void stop() { ctrl.stopEngine([this] { ++completions; }); }

    bool stopped(std::chrono::milliseconds limit = 5s)
    {
        const bool done = pump([this] { return completions > 0; }, limit);
        pump([] { return false; }, 100ms);
        return done;
    }

    // What reached the peer, in order, without searches and ABOUT.
    std::vector<std::string> database() const
    {
        std::vector<std::string> out;
        for (const auto &line : lines())
            if (line.starts_with("YXEDIT") || line.starts_with("YXDELETE") ||
                line.starts_with("YXSETDATABASE") || line.starts_with("YXSAVE") ||
                line == "END" || (line.starts_with("dropped ") && line != "dropped ABOUT"))
                out.push_back(line);
        return out;
    }

    void edit()
    {
        ctrl.database(Label, {7, 1}, "VC");
        ctrl.database(Comment, {7, 1}, "note");
        ctrl.database(Delete, {7, 1});
    }
};

const std::vector<std::string> kEdits{"YXEDITLABELDATABASE 1,7 VC", "YXEDITTEXTDATABASE \"note\"",
                                      "YXDELETEDATABASEONE", "YXSAVEDATABASE", "END"};

bool contains(const std::string &text, const char *part) { return text.find(part) != std::string::npos; }
}

TEST_CASE("ENG-06: edits behind a search reach the engine once, in order, before save and END")
{
    for (const std::string options : {"", "lossy"}) {
        CAPTURE(options);
        Shutdown s(options);
        s.search();
        s.edit();
        s.stop();
        REQUIRE(s.stopped());
        CHECK(s.database() == kEdits);
        CHECK(s.errors.empty());
        CHECK(s.completions == 1);
        CHECK(s.played.empty());
        CHECK(s.ctrl.engineState() == EngineController::EngineState::NotStarted);
    }
}

TEST_CASE("ENG-06: the legacy backend follows the same sequence")
{
    g_setenv("RANLS_ENGINE_BACKEND", "legacy", true);
    Shutdown s;
    g_unsetenv("RANLS_ENGINE_BACKEND");
    s.search();
    s.edit();
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == kEdits);
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-06: a database is saved before the engine is told to open another")
{
    Shutdown s;
    s.search();
    s.ctrl.database(Label, {7, 1}, "A");
    s.ctrl.sendConfig();
    s.ctrl.database(Select, {}, "second.db");
    s.ctrl.database(Label, {7, 1}, "B");
    s.ctrl.queryDatabase();
    s.ctrl.database(Save);
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == std::vector<std::string>{
        "YXEDITLABELDATABASE 1,7 A", "YXSAVEDATABASE", "YXSETDATABASE second.db",
        "YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"});
    const auto lines = s.lines();
    CHECK(std::ranges::count(lines, "yxquerydatabaseallt") == 0);
    CHECK(std::ranges::count(lines, "START 15") == 1);
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-06: a five second save completes under the database budget")
{
    Shutdown s("save=5000");
    s.ctrl.startEngine();
    s.ctrl.database(Select, {}, "trial.db");
    pump([] { return false; }, 100ms);
    const auto begin = std::chrono::steady_clock::now();
    s.stop();
    REQUIRE(s.stopped(9s));
    CHECK(std::chrono::steady_clock::now() - begin >= 5s);
    CHECK(s.database().back() == "END");
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-06: a hung peer reaches the outer deadline with one warning and one completion")
{
    Shutdown s("hang");
    auto cfg = s.game.engineConfig();
    cfg.databaseTimeoutMs = 600;
    cfg.shutdownTimeoutMs = 900;
    s.game.setEngineConfig(cfg);
    s.search();
    s.edit();
    const auto begin = std::chrono::steady_clock::now();
    s.stop();
    REQUIRE(s.stopped());
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    CHECK(elapsed >= 800ms);
    CHECK(elapsed < 1800ms);
    CHECK(s.completions == 1);
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "label edit, comment edit, delete"));
}

TEST_CASE("ENG-06: an engine that dies while the search is ending finishes the stop or reload")
{
    for (const bool reload : {false, true}) {
        CAPTURE(reload);
        Shutdown s("die");
        s.search();
        s.edit();
        s.states.clear();
        if (reload) {
            s.ctrl.reloadEngine();
            REQUIRE(pump([&] { return s.ctrl.engineState() == EngineController::EngineState::Idle; }));
        } else {
            s.stop();
            REQUIRE(s.stopped());
            CHECK(s.ctrl.engineState() == EngineController::EngineState::NotStarted);
        }
        pump([] { return false; }, 100ms);
        CHECK(std::ranges::count(s.states, EngineController::EngineState::Crashed) == 0);
        REQUIRE(s.errors.size() == 1);
        CHECK(contains(s.errors[0], "label edit"));
        CHECK(contains(s.errors[0], "exit code 3"));
    }
}

TEST_CASE("ENG-06: a save error is reported even when the engine also says it saved")
{
    Shutdown s("failsave");
    s.search();
    s.edit();
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == kEdits);
    CHECK(std::ranges::count_if(s.errors, [](auto &e) { return contains(e, "save error"); }) == 1);
}

TEST_CASE("ENG-06: a peer that does not confirm saves is reported as unconfirmed")
{
    Shutdown s("plain");
    s.search();
    s.edit();
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == kEdits);
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not confirmed"));
}

TEST_CASE("ENG-06: a raw search is stopped, and a generic peer gets no Yixin command")
{
    for (const std::string profile : {"", "gomocup"}) {
        CAPTURE(profile);
        Shutdown s("", profile);
        s.ctrl.startEngine();
        pump([] { return false; }, 100ms);
        s.ctrl.sendRawCommand("BEGIN");
        s.stop();
        REQUIRE(s.stopped());
        const auto lines = s.lines();
        // The Gomocup profile has no way to stop a search.
        CHECK(std::ranges::count(lines, "STOP") == (profile.empty() ? 1 : 0));
        CHECK(lines.back() == "END");
        CHECK(s.errors.empty());
        if (!profile.empty())
            CHECK(std::ranges::none_of(lines, [](auto &l) { return l.starts_with("YX"); }));
    }
}

TEST_CASE("ENG-06: an edit made while stopping is refused with a warning")
{
    Shutdown s("hang");
    auto cfg = s.game.engineConfig();
    cfg.databaseTimeoutMs = 600;
    cfg.shutdownTimeoutMs = 900;
    s.game.setEngineConfig(cfg);
    s.search();
    s.edit();
    s.stop();
    CHECK_FALSE(s.ctrl.isRunning());
    s.ctrl.database(Label, {7, 1}, "XX");
    CHECK(std::ranges::count_if(s.errors, [](auto &e) { return contains(e, "not sent"); }) == 1);
    s.ctrl.queryDatabase();
    CHECK(s.errors.size() == 1);
    REQUIRE(s.stopped());
}

TEST_CASE("ENG-06: a database that went with a crashed engine is not reported again")
{
    Shutdown s("die");
    s.ctrl.startEngine();
    pump([] { return false; }, 100ms);
    s.ctrl.database(Select, {}, "trial.db");
    s.ctrl.analyze();
    s.ctrl.sendRawCommand("STOP");
    REQUIRE(pump([&] { return s.ctrl.engineState() == EngineController::EngineState::Crashed; }));
    s.errors.clear();
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-06: questions asked before the stop do not end the wait for the save")
{
    Shutdown s("load=800 save=100");
    auto cfg = s.game.engineConfig();
    cfg.stopTimeoutMs = 200;
    s.game.setEngineConfig(cfg);
    s.ctrl.startEngine();
    pump([] { return false; }, 100ms);
    s.ctrl.database(Select, {}, "trial.db");
    s.ctrl.analyze();
    s.ctrl.stopAnalysis();
    pump([] { return false; }, 300ms); // the drain deadline has asked ABOUT
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-06: a peer that has not named itself still finishes its search before the save")
{
    Shutdown s("plain slowstop");
    std::optional<std::chrono::steady_clock::time_point> saved;
    s.proc.signal_line_sent.connect([&](auto &line) {
        if (line == "YXSAVEDATABASE") saved = std::chrono::steady_clock::now();
    });
    s.ctrl.startEngine();
    s.ctrl.sendRawCommand("yxsetdatabase trial.db");
    s.ctrl.analyze();
    const auto begin = std::chrono::steady_clock::now();
    s.stop();
    REQUIRE(s.stopped());
    REQUIRE(saved);
    CHECK(*saved - begin >= 200ms); // not before the delayed move
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not confirmed"));
}
