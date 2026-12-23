// ENG-06: stop, window close and reload deliver accepted database edits and a
// save before END, within bounded deadlines, and say what was not confirmed.
// ENG-09: the same holds for custom commands, after a failed load and for an
// engine that is not Rapfi.
#include "vendor/doctest.h"
#include "engine/engine_controller.h"
#include "engine/shutdown_deadline.h"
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
using Lines = std::vector<std::string>;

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

    // Define .ptc commands of one to three lines. The board is empty, so the
    // repeated part of a block adds no line of its own.
    void define(const std::vector<std::pair<std::string, Lines>> &commands)
    {
        const auto path = files.dir / "custom.ptc";
        std::ofstream out(path);
        out << "ptc_version = 1\nextends = \"gomocup\"\n";
        for (const auto &[name, lines] : commands) {
            out << "[[command]]\nname = \"" << name << "\"\ngroup = \"database\"\n";
            if (lines.size() == 1) {
                out << "send = \"" << lines[0] << "\"\n";
                continue;
            }
            out << "send.open = \"" << lines[0] << "\"\nsend.repeat_source = \"$currentPath\"\n"
                << "send.repeat = \"{i.y},{i.x}\"\nsend.close = \"" << lines[1] << "\"\n";
            if (lines.size() > 2) out << "send.after = \"" << lines[2] << "\"\n";
        }
        out.close();
        auto cfg = game.engineConfig();
        cfg.protocolExtensionPath = session_test::utf8(path);
        game.setEngineConfig(cfg);
    }

    void run(const std::string &name, const Lines &args = {}) { ctrl.sendCustomCommand(name, args); }

    // Start, wait for the banner, and leave a search running.
    void search(const std::string &opened = {})
    {
        ctrl.startEngine();
        if (!opened.empty()) ctrl.database(Select, {}, opened);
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

// All of these lines were read in this order, whatever came between them.
bool inOrder(const Lines &lines, const Lines &expected)
{
    auto next = expected.begin();
    for (const auto &line : lines)
        if (next != expected.end() && line == *next) ++next;
    return next == expected.end();
}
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

TEST_CASE("ENG-07: every Rapfi keeps the careful stop, whatever its version or profile")
{
    // Giving up on a move needs verified behaviour. A stop starts no search, so
    // it only needs an engine that consistently says it is Rapfi.
    session_test::Files files;
    const auto encoder = files.dir / "encoder.ext";
    std::ofstream(encoder) << "option depth type=int setter=\"INFO max_depth {value}\"\n"
                              "limit maxDepth option=depth\n"
                              "request limits=options\nrequest line=\"BEGIN\"\n";
    const std::pair<std::string, std::string> setups[] = {
        {"0.43.01", ""}, {"0.45.00", ""}, {"0.43.02", "missing/rapfi.ext"},
        {"0.44.01", session_test::utf8(encoder)}};
    for (const auto &[version, profile] : setups) {
        CAPTURE(version);
        CAPTURE(profile);
        Shutdown s("lossy version=" + version, profile);
        s.search();
        s.errors.clear(); // the rejected profile
        s.ctrl.database(Label, {7, 1}, "A");
        s.ctrl.database(Select, {}, "second.db");
        s.ctrl.database(Label, {7, 1}, "B");
        s.stop();
        REQUIRE(s.stopped());
        CHECK(s.database() == std::vector<std::string>{
            "YXEDITLABELDATABASE 1,7 A", "YXSAVEDATABASE", "YXSETDATABASE second.db",
            "YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"});
        CHECK(s.errors.empty());
    }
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

TEST_CASE("ENG-06: each shutdown step uses only the time left on the original clock")
{
    const EngineConfig cfg;
    const std::chrono::steady_clock::time_point start{};
    const ShutdownDeadline deadline(start, cfg.shutdownTimeoutMs);
    CHECK(deadline.limit(start, cfg.stopTimeoutMs) == start + 750ms);
    CHECK(deadline.limit(start + 750ms, cfg.databaseTimeoutMs) == start + 10750ms);
    CHECK(deadline.remaining(start + 10750ms, cfg.exitTimeoutMs) == 2000);
    CHECK(deadline.limit(start + 8s, cfg.databaseTimeoutMs) == start + 15s);
    CHECK(deadline.remaining(start + 14250ms, cfg.exitTimeoutMs) == 750);
    CHECK(deadline.remaining(start + 16s, cfg.exitTimeoutMs) == 0);
}

TEST_CASE("ENG-06: a failed database switch cannot apply changes to the old database")
{
    for (const bool submitted : {false, true}) {
        CAPTURE(submitted);
        Shutdown s;
        s.ctrl.startEngine();
        s.ctrl.database(Select, {}, "original.db");
        if (submitted) {
            s.ctrl.database(Select, {}, "bad.db");
            REQUIRE(pump([&] { return !s.errors.empty(); }));
            s.errors.clear();
        }
        s.ctrl.analyze();
        if (!submitted) s.ctrl.database(Select, {}, "bad.db");
        s.edit();
        s.stop();
        REQUIRE(s.stopped());
        const auto lines = s.lines();
        CHECK(std::ranges::count(lines, "YXSETDATABASE bad.db") == 1);
        CHECK(std::ranges::none_of(lines, [](auto &l) {
            return l.starts_with("YXEDIT") || l.starts_with("YXDELETE");
        }));
        REQUIRE(s.errors.size() == 1);
        CHECK(contains(s.errors[0], "label edit, comment edit, delete"));
    }
}

TEST_CASE("ENG-06: a config which disables the database saves prior edits first")
{
    for (bool enable : {false, true}) {
        CAPTURE(enable);
        Shutdown s;
        s.search();
        s.ctrl.database(Label, {7, 1}, "A");
        auto cfg = s.game.engineConfig();
        cfg.customParams["UseDatabase"] = "0";
        s.game.setEngineConfig(cfg);
        s.ctrl.sendConfig();
        if (enable) s.ctrl.database(Enable);
        s.ctrl.database(Label, {7, 1}, "B");
        s.stop();
        REQUIRE(s.stopped());
        const auto lines = s.lines();
        CHECK(std::ranges::find(lines, "YXSAVEDATABASE") <
              std::ranges::find(lines, "INFO UseDatabase 0"));
        CHECK(std::ranges::count(lines, "YXEDITLABELDATABASE 1,7 B") == int(enable));
        CHECK(std::ranges::count(lines, "YXSAVEDATABASE") == (enable ? 2 : 1));
        if (enable) CHECK(s.errors.empty());
        else {
            REQUIRE(s.errors.size() == 1);
            CHECK(contains(s.errors.front(), "label edit"));
        }
    }
}

TEST_CASE("ENG-06: a full input queue still waits for the child's exit")
{
    Shutdown s;
    auto cfg = s.game.engineConfig();
    cfg.engineArguments = "blocked";
    s.game.setEngineConfig(cfg);
    s.ctrl.startEngine();
    const std::string block(1024 * 1024 - 1, 'x');
    const std::string_view lines[] = {block};
    REQUIRE(s.proc.writeLines(lines));
    s.stop();
    CHECK(s.completions == 0);
    REQUIRE(s.stopped());
    CHECK(s.completions == 1);
    REQUIRE(s.proc.lastExit());
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors.front(), "Failed to send END"));
}

TEST_CASE("ENG-06: reload keeps the captured positions and coalesces only adjacent saves")
{
    Shutdown s;
    s.search();
    s.ctrl.database(Label, {7, 1}, "A");
    s.ctrl.database(Save);
    s.ctrl.database(Save);
    s.ctrl.stopAnalysis();
    REQUIRE(s.game.makeMove({8, 3}));
    s.ctrl.database(Comment, {7, 1}, "B");
    s.ctrl.database(Save);
    s.ctrl.reloadEngine();
    REQUIRE(pump([&] { return s.ctrl.engineState() == EngineController::EngineState::Idle; }));
    const auto lines = s.lines();
    CHECK(std::ranges::count(lines, "YXSAVEDATABASE") == 2);
    const std::vector<std::string> first{"YXEDITLABELDATABASE 1,7 A", "DONE", "YXSAVEDATABASE"};
    const std::vector<std::string> second{"YXEDITTEXTDATABASE \"B\"", "3,8", "1,7", "DONE", "YXSAVEDATABASE"};
    CHECK_FALSE(std::ranges::search(lines, first).empty());
    CHECK_FALSE(std::ranges::search(lines, second).empty());
    CHECK(s.played.empty());
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-09: a custom database switch is delivered before the label behind it")
{
    for (const bool legacy : {false, true}) {
        CAPTURE(legacy);
        if (legacy) g_setenv("RANLS_ENGINE_BACKEND", "legacy", true);
        Shutdown s;
        g_unsetenv("RANLS_ENGINE_BACKEND");
        s.define({{"opennew", {"YXSETDATABASE new.db"}}});
        s.search("old.db");
        s.run("opennew");
        s.ctrl.database(Label, {7, 1}, "B");
        s.stop();
        REQUIRE(s.stopped());
        CHECK(s.database() == Lines{"YXSETDATABASE old.db", "YXSAVEDATABASE", "YXSETDATABASE new.db",
                                    "YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"});
        CHECK(s.errors.empty());
    }
}

TEST_CASE("ENG-09: a stop sends a profile command without waiting for the reply it names")
{
    session_test::Files files;
    const auto profile = files.dir / "custom.ext";
    std::ofstream(profile) << "command opendb name=YXSETDATABASE args=string force=yes until=token:OPENED\n";
    // An answer to ABOUT would also end the wait, but only on a checked version.
    for (const std::string version : {"0.43.02", "0.45.00"}) {
        CAPTURE(version);
        Shutdown s("version=" + version, session_test::utf8(profile));
        s.search("old.db");
        s.run("opendb", {"new.db"});
        s.ctrl.database(Label, {7, 1}, "B");
        s.stop();
        REQUIRE(s.stopped());
        CHECK(s.database() == Lines{"YXSETDATABASE old.db", "YXSAVEDATABASE", "YXSETDATABASE new.db",
                                    "YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"});
        CHECK(s.errors.empty());
    }
}

TEST_CASE("ENG-09: a custom switch that fails keeps later edits out of the old database")
{
    Shutdown s;
    s.define({{"openbad", {"INFO rule 0", "YXSETDATABASE bad.db"}}});
    s.search("old.db");
    s.run("openbad");
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == Lines{"YXSETDATABASE old.db", "YXSAVEDATABASE", "YXSETDATABASE bad.db", "END"});
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not sent: label edit"));
}

TEST_CASE("ENG-09: a custom command that switches and edits at once is held back and named")
{
    // Its label is already on the way when the engine reports a failed switch.
    Shutdown s;
    s.define({{"openlabel", {"YXSETDATABASE bad.db", "YXEDITLABELDATABASE 2,2 A", "DONE"}}});
    s.search("old.db");
    s.ctrl.database(Label, {7, 1}, "A");
    s.run("openlabel");
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == Lines{"YXSETDATABASE old.db", "YXEDITLABELDATABASE 1,7 A", "YXSAVEDATABASE", "END"});
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not sent: openlabel, label edit"));
    CHECK_FALSE(contains(s.errors[0], "not confirmed")); // label A was saved first
}

TEST_CASE("ENG-09: a custom edit and a custom save reach the engine before END")
{
    Shutdown s;
    s.define({{"tag", {"yxeditlabeldatabase 2,2 A", "DONE"}}, {"keep", {"YXSAVEDATABASE"}}});
    s.search();
    s.run("tag");
    s.run("keep");
    s.stop();
    REQUIRE(s.stopped());
    const auto lines = s.lines();
    CHECK(inOrder(lines, {"yxeditlabeldatabase 2,2 A", "DONE", "YXSAVEDATABASE", "END"}));
    CHECK(std::ranges::count(lines, "YXSAVEDATABASE") == 1);
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-09: a custom setting stays between the edits around it")
{
    // An edit changes the records of the current rule and board size.
    Shutdown s;
    s.define({{"renju", {"INFO rule 4"}}});
    s.search();
    s.ctrl.database(Label, {7, 1}, "A");
    s.run("renju");
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(inOrder(s.lines(), {"YXEDITLABELDATABASE 1,7 A", "INFO rule 4", "YXEDITLABELDATABASE 1,7 B",
                              "YXSAVEDATABASE", "END"}));
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-09: a custom switch or setting with no edit behind it is still named when dropped")
{
    Shutdown s;
    s.define({{"opennew", {"YXSETDATABASE new.db"}}, {"renju", {"INFO rule 4"}}});
    s.search();
    s.ctrl.database(Label, {7, 1}, "A");
    s.run("opennew");
    s.run("renju");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == Lines{"YXEDITLABELDATABASE 1,7 A", "YXSAVEDATABASE", "END"});
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "Commands were not sent: opennew, renju"));
}

TEST_CASE("ENG-09: a typed or dialog switch or setting with no edit behind it is dropped without a word")
{
    Shutdown s;
    s.search();
    s.ctrl.database(Label, {7, 1}, "A");
    s.ctrl.sendRawCommand("YXSETDATABASE new.db");
    s.ctrl.database(Select, {}, "new.db");
    s.ctrl.sendRawCommand("INFO rule 4");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == Lines{"YXEDITLABELDATABASE 1,7 A", "YXSAVEDATABASE", "END"});
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-09: a typed edit behind a failed switch is named by its command")
{
    Shutdown s;
    s.search("old.db");
    s.ctrl.sendRawCommand("YXSETDATABASE bad.db");
    for (const auto *line : {"YXEDITLABELDATABASE 2,2 A", "DONE"}) s.ctrl.sendRawCommand(line);
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == Lines{"YXSETDATABASE old.db", "YXSAVEDATABASE", "YXSETDATABASE bad.db", "END"});
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not sent: YXEDITLABELDATABASE"));
}

TEST_CASE("ENG-09: a stop drops and names a custom search, whatever else it sends")
{
    // setup=position sends START, INFO and a board before the search itself.
    session_test::Files files;
    const auto profile = files.dir / "custom.ext";
    std::ofstream(profile) << "command solve name=YXVCN args=int setup=position force=yes\n";
    Shutdown s("", session_test::utf8(profile));
    s.define({{"tagsearch", {"YXEDITLABELDATABASE 2,2 A", "DONE", "YXNBEST 1"}}});
    s.search();
    s.run("solve", {"5"});
    s.run("tagsearch");
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    const auto lines = s.lines();
    CHECK(std::ranges::count(lines, "START 15") == 0);
    CHECK(std::ranges::count(lines, "YXVCN 5") == 0);
    CHECK(std::ranges::count_if(lines, [](auto &l) { return l.starts_with("YXNBEST"); }) == 1);
    CHECK(s.database() == Lines{"YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"});
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "Commands were not sent: solve, tagsearch"));
}

TEST_CASE("ENG-09: the later lines of a typed comment are text and not commands")
{
    // Rapfi reads a quoted comment over several lines.
    const Lines comment{"YXEDITTEXTDATABASE \"first line", "TURN 5 is the key move\"", "DONE"};
    Shutdown s;
    s.search();
    for (const auto &line : comment) s.ctrl.sendRawCommand(line);
    s.stop();
    REQUIRE(s.stopped());
    CHECK(inOrder(s.lines(), comment));
    CHECK(s.database() == Lines{comment[0], "YXSAVEDATABASE", "END"});
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-09: database use on a later line of a custom command counts once it is sent")
{
    SUBCASE("an edit has to be saved")
    {
        Shutdown s("plain");
        s.define({{"tag", {"INFO rule 0", "YXEDITLABELDATABASE 2,2 A", "DONE"}}});
        s.ctrl.startEngine();
        s.run("tag");
        s.stop();
        REQUIRE(s.stopped());
        REQUIRE(s.errors.size() == 1);
        CHECK(contains(s.errors[0], "not confirmed"));
    }
    SUBCASE("a switch ends an earlier disable")
    {
        Shutdown s;
        s.define({{"opennew", {"INFO rule 0", "YXSETDATABASE new.db"}}});
        s.ctrl.startEngine();
        s.ctrl.database(Disable);
        s.run("opennew");
        pump([] { return false; }, 100ms);
        s.ctrl.analyze();
        s.ctrl.database(Label, {7, 1}, "B");
        s.stop();
        REQUIRE(s.stopped());
        CHECK(s.database() == Lines{"YXSETDATABASE new.db", "YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"});
        CHECK(s.errors.empty());
    }
}

TEST_CASE("ENG-09: a database that opens after a failed load takes edits again")
{
    // Rapfi reports no finished load for a file that did not exist.
    for (const std::string path : {"new.db", "second.db"}) {
        for (const bool together : {false, true}) {
            for (const bool edit : {false, true}) {
                CAPTURE(path);
                CAPTURE(together);
                CAPTURE(edit);
                Shutdown s;
                s.ctrl.startEngine();
                s.ctrl.database(Select, {}, "bad.db");
                if (!together) REQUIRE(pump([&] { return !s.errors.empty(); }));
                s.ctrl.database(Select, {}, path);
                pump([] { return false; }, 100ms);
                REQUIRE(s.errors.size() == 1); // the failed load
                s.errors.clear();
                s.ctrl.analyze();
                if (edit) s.ctrl.database(Label, {7, 1}, "B");
                s.stop();
                REQUIRE(s.stopped());
                Lines expected{"YXSETDATABASE bad.db", "YXSETDATABASE " + path};
                if (edit) expected.push_back("YXEDITLABELDATABASE 1,7 B");
                expected.insert(expected.end(), {"YXSAVEDATABASE", "END"});
                CHECK(s.database() == expected);
                CHECK(s.errors.empty());
            }
        }
    }
}

TEST_CASE("ENG-09: a switch that waits behind a search can follow a failed load")
{
    Shutdown s;
    s.ctrl.startEngine();
    s.ctrl.database(Select, {}, "old.db");
    s.ctrl.database(Select, {}, "bad.db");
    REQUIRE(pump([&] { return !s.errors.empty(); }));
    s.errors.clear();
    s.ctrl.analyze();
    s.ctrl.database(Select, {}, "new.db");
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == Lines{"YXSETDATABASE old.db", "YXSETDATABASE bad.db", "YXSAVEDATABASE",
                                "YXSETDATABASE new.db", "YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"});
    CHECK(s.errors.empty());
}

TEST_CASE("ENG-09: after a load that really failed, the open database is saved and edits are held back")
{
    for (const bool edit : {false, true}) {
        CAPTURE(edit);
        Shutdown s;
        s.ctrl.startEngine();
        s.ctrl.database(Select, {}, "old.db");
        s.ctrl.database(Label, {3, 3}, "A");
        s.ctrl.database(Select, {}, "bad.db");
        REQUIRE(pump([&] { return !s.errors.empty(); }));
        s.errors.clear();
        s.ctrl.analyze();
        if (edit) s.ctrl.database(Label, {7, 1}, "B");
        s.stop();
        REQUIRE(s.stopped());
        CHECK(s.database() == Lines{"YXSETDATABASE old.db", "YXEDITLABELDATABASE 3,3 A",
                                    "YXSETDATABASE bad.db", "YXSAVEDATABASE", "END"});
        REQUIRE(s.errors.size() == size_t(edit));
        if (edit) CHECK(contains(s.errors[0], "not sent: label edit"));
    }
}

TEST_CASE("ENG-09: only another switch ends a failed one, and not the file of a merge or split")
{
    for (const std::string command : {"YXDBMERGE", "YXDBSPLIT"}) {
        for (const bool again : {false, true}) {
            CAPTURE(command);
            CAPTURE(again);
            Shutdown s;
            s.ctrl.startEngine();
            s.ctrl.database(Select, {}, "old.db");
            s.ctrl.database(Select, {}, "bad.db");
            REQUIRE(pump([&] { return !s.errors.empty(); }));
            s.errors.clear();
            s.ctrl.sendRawCommand(command + " part.db");
            if (again) s.ctrl.database(Select, {}, "new.db");
            pump([] { return false; }, 100ms);
            s.ctrl.analyze();
            s.ctrl.database(Label, {7, 1}, "B");
            s.stop();
            REQUIRE(s.stopped());
            const auto lines = s.lines();
            CHECK(std::ranges::count(lines, command + " part.db") == 1);
            CHECK(std::ranges::count(lines, "YXEDITLABELDATABASE 1,7 B") == int(again));
            CHECK(std::ranges::count(lines, "YXSAVEDATABASE") == 1);
            REQUIRE(s.errors.size() == size_t(!again));
            if (!again) CHECK(contains(s.errors[0], "not sent: label edit"));
        }
    }
}

TEST_CASE("ENG-09: only Rapfi can show with an opening line that a failed load is over")
{
    // Another engine gives no ordered reply, so an error may still follow.
    Shutdown s("plain");
    s.ctrl.startEngine();
    s.ctrl.database(Select, {}, "bad.db");
    s.ctrl.database(Select, {}, "new.db");
    pump([] { return false; }, 100ms);
    REQUIRE(s.errors.size() == 1);
    s.errors.clear();
    s.ctrl.analyze();
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == Lines{"YXSETDATABASE bad.db", "YXSETDATABASE new.db", "YXSAVEDATABASE", "END"});
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not sent: label edit"));
}

TEST_CASE("ENG-09: another engine reads the edits on both sides of a setting or a save, and a final save")
{
    Shutdown s("plain");
    s.search();
    s.ctrl.database(Label, {7, 1}, "A");
    Lines expected{"YXEDITLABELDATABASE 1,7 A", "YXEDITLABELDATABASE 1,7 B", "YXSAVEDATABASE", "END"};
    std::string between;
    SUBCASE("settings from the dialog")
    {
        s.ctrl.sendConfig();
        between = "START 15";
    }
    SUBCASE("a typed setting")
    {
        between = "INFO rule 1";
        s.ctrl.sendRawCommand(between);
    }
    SUBCASE("a save")
    {
        s.ctrl.database(Save);
        between = "YXSAVEDATABASE";
        expected.insert(expected.begin() + 1, between);
    }
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(s.database() == expected);
    CHECK(inOrder(s.lines(), {expected[0], between, "YXEDITLABELDATABASE 1,7 B"}));
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not confirmed"));
    CHECK_FALSE(contains(s.errors[0], "not sent"));
}

TEST_CASE("ENG-09: another engine is not told to open a database when edits wait behind it")
{
    // It could not show whether the database opened before the edit follows.
    for (const bool earlier : {false, true}) {
        CAPTURE(earlier);
        Shutdown s("plain");
        s.search();
        if (earlier) s.ctrl.database(Label, {7, 1}, "A");
        s.ctrl.database(Select, {}, "second.db");
        s.ctrl.database(Label, {7, 1}, "B");
        s.stop();
        REQUIRE(s.stopped());
        Lines expected{"YXSAVEDATABASE", "END"};
        if (earlier) expected.insert(expected.begin(), "YXEDITLABELDATABASE 1,7 A");
        CHECK(s.database() == expected);
        REQUIRE(s.errors.size() == 1);
        CHECK(contains(s.errors[0], "not sent: label edit"));
        CHECK(contains(s.errors[0], "not confirmed") == earlier); // only the first edit is at risk
    }
}

TEST_CASE("ENG-09: a Rapfi that stops answering after a settings change is still told to save")
{
    Shutdown s("hang=START");
    auto cfg = s.game.engineConfig();
    cfg.databaseTimeoutMs = 300;
    cfg.shutdownTimeoutMs = 600;
    s.game.setEngineConfig(cfg);
    Lines sent;
    s.proc.signal_line_sent.connect([&](auto &line) { sent.push_back(line); });
    s.search();
    s.ctrl.database(Label, {7, 1}, "A");
    s.ctrl.sendConfig();
    s.ctrl.database(Label, {7, 1}, "B");
    s.stop();
    REQUIRE(s.stopped());
    CHECK(inOrder(sent, {"YXEDITLABELDATABASE 1,7 A", "START 15", "YXSAVEDATABASE", "END"}));
    CHECK(std::ranges::count(sent, "YXEDITLABELDATABASE 1,7 B") == 0);
    REQUIRE(s.errors.size() == 1);
    CHECK(contains(s.errors[0], "not sent: label edit"));
    CHECK(contains(s.errors[0], "not confirmed"));
}
