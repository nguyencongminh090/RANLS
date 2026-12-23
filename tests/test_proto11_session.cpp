#include "vendor/doctest.h"
#include "engine/engine_controller.h"
#include "session_files.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <vector>

namespace {
template<class Predicate>
bool pump(Predicate done, int timeoutMs = 3000)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!done()) {
        if (std::chrono::steady_clock::now() > end) return false;
        if (!g_main_context_iteration(nullptr, false)) g_usleep(1000);
    }
    return true;
}

struct SessionFixture {
    std::vector<std::string> sent, received, diagnostics, errors, log;
    std::vector<Coord> played;
    GameState game;
    EngineProcess proc;
    EngineController ctrl{game, proc};

    void reply(const std::string &line) { proc.signal_line_received.emit(line); }
    auto count(const std::string &line) const { return std::count(sent.begin(), sent.end(), line); }

    explicit SessionFixture(int size = 15) : game(size)
    {
        EngineConfig cfg;
        cfg.enginePath = SESSION_PEER_PATH;
        game.setEngineConfig(cfg);
        proc.signal_line_sent.connect([this](auto &line) { sent.push_back(line); });
        proc.signal_line_received.connect([this](auto &line) { received.push_back(line); });
        proc.signal_error_received.connect([this](auto &line) { diagnostics.push_back(line); });
        ctrl.signal_engine_move.connect([this](Coord c) { played.push_back(c); });
        ctrl.signal_engine_output.connect([this](auto type, auto line) {
            log.push_back(line);
            if (type == "Error") errors.push_back(line);
        });
    }

    // A live child that reads everything and says only what reply() injects.
    static EngineConfig silent(EngineConfig cfg)
    {
        cfg.engineArguments = "hold";
        cfg.stopTimeoutMs = 50;
        return cfg;
    }
};

constexpr const char *kDisposable = "MESSAGE RANLS disposable 1 (fixture)";
constexpr const char *kBanner = "MESSAGE Rapfi 0.44.01 (fixture)";
constexpr const char *kAbout = "name=\"Rapfi\", version=\"0.44.01\", author=\"fixture\"";
}

TEST_CASE("PROTO-11: reference transcript from startup through both analysis modes, query and move")
{
    for (int size : {9, 15, 20}) {
        SessionFixture f(size);
        REQUIRE(f.game.makeMove({size - 1, 0}));
        const std::string stone = "0," + std::to_string(size - 1) + ",1";
        auto cfg = f.game.engineConfig();
        cfg.timeoutTurn = 1234;
        cfg.maxNodes = 321;
        cfg.threads = 2;
        cfg.hashSizeMB = 32;
        cfg.customParams["SHOW_DETAIL"] = "1";
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        for (int detail = 0; detail <= 3; ++detail) {
            cfg.showDetail = detail;
            f.game.setEngineConfig(cfg);
            f.sent.clear();
            f.ctrl.sendConfig();
            CHECK(f.sent == std::vector<std::string>{
                "YXSHOWINFO", "START " + std::to_string(size), "INFO timeout_turn 1234",
                "INFO timeout_match 0", "INFO time_increment 0", "INFO max_depth 100",
                "INFO max_node 321", "INFO thread_num 2", "INFO hash_size 32768",
                "INFO SHOW_DETAIL " + std::to_string(detail), "INFO SHOW_DETAIL 1", "INFO rule 0"});
        }
        REQUIRE(pump([&]{ return f.diagnostics.size() == 4 && f.received.size() == 4; }));
        CHECK(f.diagnostics.back() == "diagnostic");
        CHECK(f.received.back() == "OK");
        int flushed = 0;
        f.game.signal_engine_analysis.connect([&] { ++flushed; });
        for (bool restricted : {false, true}) {
            f.sent.clear();
            if (restricted) f.ctrl.analyzeMoves({{4, 1}});
            else f.ctrl.analyze();
            std::vector<std::string> expected{"YXBOARD", stone, "DONE"};
            if (restricted) expected.insert(expected.end(), {"YXANALZ", "1,4", "DONE"});
            else expected.push_back("YXNBEST 1");
            CHECK(f.sent == expected);
            REQUIRE(pump([&]{ return !f.game.isAnalyzing(); }));
            REQUIRE(f.game.pvLines().size() == 1);
            CHECK(f.game.pvLines()[0].moves == std::vector<Coord>{{4, 1}, {0, size - 1}});
            CHECK(f.game.pvLines()[0].nodes == 11);
            CHECK(f.game.pvLines()[0].score == doctest::Approx(0.61));
            CHECK(f.game.engineStatus().nodes == 115);
            CHECK(f.played.empty());
        }
        CHECK(flushed == 2);
        int refresh = 0, done = 0;
        std::vector<DatabaseEntry> entries;
        f.ctrl.signal_database_refresh.connect([&] { ++refresh; });
        f.ctrl.signal_database_done.connect([&] { ++done; });
        f.ctrl.signal_database_entry.connect([&](auto &entry){ entries.push_back(entry); });
        f.sent.clear();
        f.ctrl.queryDatabase();
        REQUIRE(pump([&]{ return done == 1; }));
        CHECK(refresh == 1);
        REQUIRE(entries.size() == 1);
        CHECK(entries[0].label == "VC");
        CHECK(entries[0].boardText == "win  in 4");
        CHECK(f.errors.size() == 1);
        f.ctrl.requestEngineMove();
        REQUIRE(pump([&]{ return !f.game.isAnalyzing(); }));
        CHECK(f.sent == std::vector<std::string>{"yxquerydatabaseallt",
            "0," + std::to_string(size - 1), "DONE", "BOARD", stone, "DONE"});
        CHECK(f.played == std::vector<Coord>{{2, 3}});
        CHECK(f.game.currentPath() == std::vector<Coord>{{size - 1, 0}});
        f.ctrl.stopEngine();
        REQUIRE(pump([&]{ return !f.ctrl.isStarted(); }));
    }
}

TEST_CASE("PROTO-11: subprocess arguments, cwd, fragmented CRLF, separate stderr flood and EOF")
{
    const auto old = std::filesystem::current_path();
    session_test::Files files;
    const auto cwd = files.dir / std::filesystem::path(u8"session-đường");
    std::filesystem::create_directories(cwd);
    SessionFixture f;
    int deaths = 0;
    f.proc.signal_process_died.connect([&]{ ++deaths; });
    REQUIRE(f.proc.start(SESSION_PEER_PATH, {"pipes", "two words"}, session_test::utf8(cwd)));
    REQUIRE(pump([&]{ return !f.diagnostics.empty() && f.diagnostics.back() == "done"; }));
    const std::string_view release[] = {"finish"};
    REQUIRE(f.proc.writeLines(release));
    REQUIRE(pump([&]{ return deaths > 0; }));
    CHECK(deaths == 1);
    CHECK(f.diagnostics.size() == 2001);
    CHECK(f.received == std::vector<std::string>{"two words in " + session_test::utf8(cwd.filename()), "partial"});
    CHECK(std::filesystem::current_path() == old);
}

TEST_CASE("PROTO-11: stalled input never blocks the context and shutdown is bounded")
{
    SessionFixture f;
    REQUIRE(f.proc.start(SESSION_PEER_PATH, {"blocked"}));
    std::string payload(600000, 'p');
    const std::string_view lines[] = {"BOARD", payload, "DONE"};
    const auto begin = std::chrono::steady_clock::now();
    CHECK(f.proc.writeLines(lines));
    CHECK_FALSE(f.proc.writeLines(lines)); // queue bound, no partial admission
    REQUIRE(f.sent.size() == 3);
    bool stopped = false;
    f.proc.stopAsync([&]{ stopped = true; });
    CHECK(std::chrono::steady_clock::now() - begin < std::chrono::milliseconds(300));
    REQUIRE(pump([&]{ return stopped; }, 3500));
}

TEST_CASE("PROTO-11: block failure retires its child once, invalid input sends nothing")
{
    SessionFixture f;
    int deaths = 0;
    f.proc.signal_process_died.connect([&]{ ++deaths; });
    REQUIRE(f.proc.start(SESSION_PEER_PATH, {"broken"}));
    const std::string_view malformed[] = {"BOARD", "bad\nEND", "DONE"};
    CHECK_FALSE(f.proc.writeLines(malformed));
    CHECK(f.sent.empty());
    std::string payload(600000, 'p');
    const std::string_view lines[] = {"BOARD", payload, "DONE"};
    REQUIRE(f.proc.writeLines(lines));
    REQUIRE(pump([&]{ return deaths == 1; }));
    CHECK_FALSE(f.proc.isRunning());
    CHECK_FALSE(f.diagnostics.empty());
    CHECK(f.proc.start(SESSION_PEER_PATH));
    CHECK(deaths == 1);
}

TEST_CASE("PROTO-11: STOP and YXSTOP drain a late move before database and play")
{
    for (bool play : {false, true}) for (bool yx : {false, true}) {
        SessionFixture f;
        auto cfg = f.game.engineConfig();
        cfg.engineArguments = "late";
        cfg.useYxStop = yx;
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        if (play) f.ctrl.requestEngineMove();
        else f.ctrl.analyze();
        f.sent.clear();
        f.ctrl.stopAnalysis();
        f.ctrl.stopAnalysis();
        REQUIRE(f.game.makeMove({8, 3}));
        f.ctrl.queryDatabase();
        f.ctrl.requestEngineMove();
        CHECK(f.sent == std::vector<std::string>{yx ? "YXSTOP" : "STOP"});
        REQUIRE(pump([&]{ return !f.played.empty(); }));
        CHECK(f.played == std::vector<Coord>{{2, 3}});
        CHECK(f.sent == std::vector<std::string>{yx ? "YXSTOP" : "STOP",
            "yxquerydatabaseallt", "3,8", "DONE", "BOARD", "3,8,1", "DONE"});
    }
}

TEST_CASE("PROTO-11: a stale position cannot launch a queued search or deliver its analysis")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.engineArguments = "hold";
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.ctrl.analyze();
    f.ctrl.stopAnalysis();
    f.ctrl.requestEngineMove();
    f.ctrl.queryDatabase();
    REQUIRE(f.game.makeMove({4, 2}));
    f.sent.clear();
    f.proc.signal_line_received.emit("MESSAGE REALTIME BEST 2,3");
    f.proc.signal_line_received.emit("2,3");
    CHECK(f.played.empty());
    CHECK(f.sent.empty());
    CHECK_FALSE(f.game.isAnalyzing());
    CHECK(f.game.pvLines().empty());
}

TEST_CASE("PROTO-11: database blocks preserve child paths and labels, mutations never retry")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.engineArguments = "hold";
    cfg.stopTimeoutMs = 50;
    f.game.setEngineConfig(cfg);
    REQUIRE(f.game.makeMove({8, 3}));
    f.ctrl.startEngine();
    using enum DatabaseOperation;
    f.reply(kDisposable);
    f.ctrl.database(Select, {}, "trial copy.db");
    f.ctrl.queryDatabase();
    f.proc.signal_line_received.emit("MESSAGE DATABASE REFRESH");
    f.proc.signal_line_received.emit("MESSAGE DATABASE DONE");
    f.ctrl.database(Label, {7, 1}, "VC");
    f.ctrl.database(Comment, {7, 1}, "a comment with  spaces");
    f.ctrl.database(Delete, {7, 1});
    f.ctrl.queryDatabase();
    f.ctrl.database(Save);
    CHECK(f.sent == std::vector<std::string>{
        "YXSETDATABASE trial copy.db", "yxquerydatabaseallt", "3,8", "DONE",
        "YXEDITLABELDATABASE 1,7 VC", "3,8", "DONE",
        "YXEDITTEXTDATABASE \"a comment with  spaces\"", "3,8", "1,7", "DONE",
        "YXDELETEDATABASEONE", "3,8", "1,7", "DONE", "yxquerydatabaseallt", "3,8", "DONE"});
    f.proc.signal_line_received.emit("MESSAGE DATABASE REFRESH");
    f.proc.signal_line_received.emit("MESSAGE DATABASE DONE");
    f.proc.signal_line_received.emit("MESSAGE DATABASE TEXT \"a comment with  spaces\"");
    f.proc.signal_line_received.emit("MESSAGE DATABASE LOAD DONE");
    f.proc.signal_line_received.emit("MESSAGE DATABASE SAVE START \"trial copy.db\"");
    f.proc.signal_line_received.emit("MESSAGE DATABASE SAVE DONE");
    CHECK(f.sent.back() == "YXSAVEDATABASE");
    CHECK(f.errors.empty());
    f.reply("OK");
    auto child = f.proc.pid();
    f.ctrl.analyze();
    f.ctrl.stopAnalysis();
    f.ctrl.database(Disable);
    f.ctrl.requestEngineMove();
    // Silence can mean that the file is being read or written.
    CHECK_FALSE(pump([&]{ return f.proc.pid() != child; }, 400));
    CHECK(f.count("BOARD") == 0);
    f.reply("5,2");
    CHECK(f.game.isAnalyzing());
    // Submitting a disable is no proof that it ran. Even a disposable
    // peer must finish the stopped move. Its edits are never repeated.
    f.ctrl.stopAnalysis();
    f.ctrl.requestEngineMove();
    CHECK_FALSE(pump([&]{ return f.proc.pid() != child; }, 400));
    CHECK(f.count("BOARD") == 1);
    f.reply("4,1");
    CHECK(f.played.empty());
    CHECK(f.game.isAnalyzing());
    CHECK(f.count("YXSETDATABASE trial copy.db") == 1);
    CHECK(f.count("YXDELETEDATABASEONE") == 1);
    CHECK(f.count("BOARD") == 2);
}

TEST_CASE("PROTO-11: generic peer, no Yixin leakage, and no silent broadening of analysis")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.protocolProfilePath = "gomocup";
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.ctrl.sendConfig();
    f.ctrl.analyze();
    f.ctrl.analyzeMoves({{4, 1}});
    f.ctrl.queryDatabase();
    CHECK_FALSE(f.game.isAnalyzing());
    CHECK(f.errors.size() == 2);
    f.ctrl.requestEngineMove();
    REQUIRE(pump([&]{ return !f.played.empty(); }));
    CHECK(f.sent == std::vector<std::string>{"START 15", "INFO timeout_turn 0",
        "INFO timeout_match 0", "INFO rule 0", "BEGIN"});
    f.ctrl.stopEngine();
    REQUIRE(pump([&]{ return !f.ctrl.isStarted(); }));
    CHECK(f.sent.back() == "END");
}

TEST_CASE("PROTO-11: profile-only typed reply and frame, errors roll back atomically")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    session_test::Files files;
    const auto path = files.dir / "proto11-test.ext";
    cfg.protocolProfilePath = session_test::utf8(path);
    std::ofstream(path) << R"PROFILE(command estimate name=EVALUATE args=int until=custom:value
doc estimate Evaluate a number
parse value regex="^VALUE (-?[0-9]+)$" fields=number:int
command report name=FRAME until=custom:report
frame report open="^BEGIN-REPORT$" close="^END-REPORT$"
field result regex="^RESULT ([0-9]+)$" type=int
map report custom:report result=result
)PROFILE";
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    REQUIRE(f.ctrl.customCommandNames() == std::vector<std::string>{"estimate", "report"});
    CHECK(f.ctrl.customCommandGroup("estimate") == "Evaluate a number");
    f.ctrl.sendCustomCommand("estimate", {"bad"});
    CHECK(f.sent.empty());
    REQUIRE_FALSE(f.errors.empty());
    f.ctrl.sendCustomCommand("estimate", {"-0042"});
    f.ctrl.sendRawCommand("ABOUT");
    CHECK(f.sent == std::vector<std::string>{"EVALUATE -42"});
    REQUIRE(pump([&]{ return f.sent.back() == "ABOUT"; }));
    CHECK(std::find(f.log.begin(), f.log.end(), "value number=-42") != f.log.end());
    f.ctrl.sendCustomCommand("report", {});
    f.ctrl.sendRawCommand("NEXT");
    REQUIRE(pump([&]{ return f.sent.back() == "NEXT"; }));
    CHECK(std::find(f.log.begin(), f.log.end(), "report result=123") != f.log.end());

    for (const auto *invalid : {"bogus directive", "command db name=SHADOW",
                                "parse bad regex=\".*\"", "command a name=A until=custom:noSuchReply"}) {
        std::ofstream(path) << "command newone name=ONE\n" << invalid << "\n";
        f.errors.clear();
        f.ctrl.reloadEngine();
        REQUIRE(pump([&]{ return f.ctrl.engineState() == EngineController::EngineState::Idle; }));
        REQUIRE_FALSE(f.errors.empty());
        CHECK(f.errors.front().find("proto11-test.ext:2:") != std::string::npos);
        CHECK(f.ctrl.customCommandNames() == std::vector<std::string>{"estimate", "report"});
    }
}

TEST_CASE("PROTO-11: raw search terminals cannot satisfy a later play or hide STOP")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.engineArguments = "hold";
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.ctrl.sendRawCommand("ABOUT\nEND");
    CHECK(f.sent.empty());
    f.ctrl.sendRawCommand("BEGIN");
    f.ctrl.requestEngineMove();
    CHECK(f.sent == std::vector<std::string>{"BEGIN"});
    f.proc.signal_line_received.emit("1,2");
    CHECK(f.played.empty());
    CHECK(f.game.isAnalyzing());
    f.ctrl.sendRawCommand("YXSTOP");
    CHECK(f.sent.back() == "YXSTOP");
    CHECK_FALSE(f.game.isAnalyzing());
    f.proc.signal_line_received.emit("2,3");
    CHECK(f.played.empty());
    f.ctrl.sendRawCommand("BOARD");
    f.ctrl.sendRawCommand("7,7,1");
    f.ctrl.sendRawCommand("STOP");
    f.ctrl.sendRawCommand("ABOUT");
    CHECK(f.sent.back() == "ABOUT");
    CHECK(std::count(f.sent.begin(), f.sent.end(), "7,7,1") == 0);
    f.ctrl.sendRawCommand("YXBOARD");
    f.ctrl.sendRawCommand("3,2,1");
    f.ctrl.sendRawCommand("DONE");
    CHECK(f.sent.back() == "DONE");
}

TEST_CASE("PROTO-11: recoverable ERROR, force, fatal desync and restart")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.engineArguments = "hold";
    session_test::Files files;
    const auto path = files.dir / "proto11-fatal.ext";
    cfg.protocolProfilePath = session_test::utf8(path);
    std::ofstream(path) << R"PROFILE(command wait name=WAIT until=token:OK
command force name=FORCE force=yes until=token:OK
fatal regex="^ERROR fatal"
)PROFILE";
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.ctrl.analyze();
    f.proc.signal_line_received.emit("ERROR nonfatal");
    CHECK(f.game.isAnalyzing());
    f.ctrl.sendCustomCommand("wait", {});
    CHECK(f.errors.back() == "Engine is busy");
    f.ctrl.sendCustomCommand("force", {});
    CHECK_FALSE(f.game.isAnalyzing());
    CHECK(f.sent.back() == "STOP");
    f.proc.signal_line_received.emit("1,3");
    CHECK(f.sent.back() == "FORCE");
    f.ctrl.requestEngineMove();
    CHECK_FALSE(f.game.isAnalyzing());
    f.proc.signal_line_received.emit("OK");
    CHECK(f.game.isAnalyzing());
    f.proc.signal_line_received.emit("ERROR fatal: corrupt");
    CHECK_FALSE(f.game.isAnalyzing());
    CHECK(f.ctrl.engineState() == EngineController::EngineState::Crashed);
    CHECK_FALSE(f.proc.isRunning());
    f.ctrl.startEngine();
    f.ctrl.requestEngineMove();
    CHECK(f.game.isAnalyzing());
    f.proc.signal_line_received.emit("2,5");
    CHECK(f.played == std::vector<Coord>{{5, 2}});
}

TEST_CASE("PROTO-11: stop from a Starting observer cancels spawn")
{
    SessionFixture f;
    bool completed = false;
    f.ctrl.signal_state_changed.connect([&](auto state) {
        if (state == EngineController::EngineState::Starting)
            f.ctrl.stopEngine([&]{ completed = true; });
    });
    f.ctrl.startEngine();
    CHECK(completed);
    CHECK_FALSE(f.proc.isRunning());
    CHECK(f.ctrl.engineState() == EngineController::EngineState::NotStarted);
}

TEST_CASE("PROTO-11: a terminal line aborts a custom frame and flushes the replayed PV once")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.engineArguments = "hold";
    session_test::Files files;
    const auto path = files.dir / "proto11-replay.ext";
    cfg.protocolProfilePath = session_test::utf8(path);
    std::ofstream(path) << R"PROFILE(frame report open="^REPORT$" close="^END-REPORT$"
field result regex="^RESULT ([0-9]+)$" type=int
map report custom:report result=result
)PROFILE";
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.proc.signal_line_received.emit("REPORT");
    f.proc.signal_line_received.emit("RESULT 88");
    f.proc.signal_line_received.emit("END-REPORT");
    CHECK(std::count(f.log.begin(), f.log.end(), "report result=88") == 1);
    int flushCount = 0;
    f.game.signal_engine_analysis.connect([&]{ ++flushCount; });
    f.ctrl.analyze();
    for (const auto *line : {"REPORT", "INFO PV 0", "INFO NODES 412", "INFO BESTLINE 1,7",
                             "INFO PV DONE", "1,7"}) f.proc.signal_line_received.emit(line);
    CHECK_FALSE(f.game.isAnalyzing());
    CHECK(flushCount == 1);
    REQUIRE(f.game.pvLines().size() == 1);
    CHECK(f.game.pvLines().front().nodes == 412);
    CHECK(std::count(f.log.begin(), f.log.end(), "REPORT") == 2);
}

TEST_CASE("PROTO-11: profile rollback rejects a conflicting case-insensitive .ptc command")
{
    session_test::Files files;
    const auto profile = files.dir / "profile.ext";
    const auto extension = files.dir / "add.ptc";
    std::ofstream(profile) << "command test name=FIRST\n";
    std::ofstream(extension) << "ptc_version = 1\nextends = \"gomocup\"\n[[command]]\n"
                                "name = \"Test\"\ngroup = \"info\"\nsend = \"SECOND\"\n";
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.protocolProfilePath = session_test::utf8(profile);
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    REQUIRE(f.ctrl.customCommandNames() == std::vector<std::string>{"test"});
    cfg.protocolExtensionPath = session_test::utf8(extension);
    f.game.setEngineConfig(cfg);
    f.ctrl.reloadEngine();
    REQUIRE(pump([&]{ return f.ctrl.engineState() == EngineController::EngineState::Idle; }));
    CHECK(f.ctrl.customCommandNames() == std::vector<std::string>{"test"});
    REQUIRE_FALSE(f.errors.empty());
    CHECK(f.errors.front().find("profile.ext:1:") != std::string::npos);
    f.ctrl.sendCustomCommand("test", {});
    CHECK(f.sent.back() == "FIRST");
}

TEST_CASE("PROTO-11: stopping from an error observer cancels startup and timeout recovery")
{
    for (const auto *greeting : {"OK", kBanner}) {
        SessionFixture f;
        auto cfg = SessionFixture::silent(f.game.engineConfig());
        cfg.protocolProfilePath = "missing-proto11-profile.ext";
        f.game.setEngineConfig(cfg);
        f.ctrl.signal_engine_output.connect([&](const auto &type, const auto &) {
            if (type == "Error") f.ctrl.stopEngine();
        });
        f.ctrl.startEngine();
        CHECK_FALSE(f.proc.isRunning());
        CHECK_FALSE(f.ctrl.isStarted());
        cfg.protocolProfilePath.clear();
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        f.reply(greeting);
        f.ctrl.analyze();
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        REQUIRE(pump([&]{ return !f.ctrl.isStarted(); }));
        CHECK_FALSE(f.proc.isRunning());
        CHECK(f.count("BOARD") == 0);
    }
}

TEST_CASE("PROTO-11: a slow, silent or unopened database costs neither the engine nor later rows")
{
    SessionFixture f;
    f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
    f.ctrl.startEngine();
    const auto child = f.proc.pid();
    int entries = 0;
    f.ctrl.signal_database_entry.connect([&](const auto &){ ++entries; });

    // A load can take minutes or fail without a word, so nothing waits for it.
    f.ctrl.database(DatabaseOperation::Select, {}, "fixture.db");
    f.ctrl.queryDatabase();
    f.ctrl.requestEngineMove();
    CHECK(f.sent == std::vector<std::string>{
        "YXSETDATABASE fixture.db", "yxquerydatabaseallt", "DONE", "BOARD", "DONE"});
    f.reply("MESSAGE DATABASE REFRESH");
    f.reply("MESSAGE DATABASE DONE");
    f.reply("3,2");
    CHECK(f.played.size() == 1);

    // Rows of a superseded query stay hidden. If the rest never comes, the
    // next query and its rows still go through, on the same child.
    f.sent.clear();
    f.ctrl.queryDatabase();
    REQUIRE(f.game.makeMove({8, 3}));
    f.ctrl.queryDatabase();
    f.reply("MESSAGE DATABASE 2 3 22083 -6 5 1 1 stale");
    CHECK(entries == 0);
    CHECK(f.sent == std::vector<std::string>{"yxquerydatabaseallt", "DONE"});
    REQUIRE(pump([&]{ return f.sent.size() > 2; }, 4500));
    CHECK(f.proc.pid() == child);
    CHECK(f.sent == std::vector<std::string>{
        "yxquerydatabaseallt", "DONE", "yxquerydatabaseallt", "3,8", "DONE"});
    f.reply("MESSAGE DATABASE 2 3 22083 -6 5 1 1 current");
    CHECK(entries == 1);
    f.ctrl.requestEngineMove();
    CHECK(f.sent.back() == "DONE");
    CHECK(f.count("BOARD") == 1);
    CHECK(f.errors.empty());
}

TEST_CASE("PROTO-11: a stopped Rapfi is asked, never replaced, however long it stays busy")
{
    for (const char *backend : {"managed", "legacy"}) for (bool move : {true, false}) {
        CAPTURE(backend);
        g_setenv("RANLS_ENGINE_BACKEND", backend, true);
        SessionFixture f;
        g_unsetenv("RANLS_ENGINE_BACKEND");
        f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
        f.ctrl.startEngine();
        const auto child = f.proc.pid();
        f.reply(kBanner);
        f.ctrl.analyze();
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        f.sent.clear();
        REQUIRE(pump([&]{ return f.sent.size() == 3; }));
        CHECK(f.sent == std::vector<std::string>{"ABOUT", "ABOUT", "ABOUT"});
        REQUIRE(f.errors.size() == 1);
        CHECK(f.errors[0].find("!engine reload") != std::string::npos);
        // Rapfi ignores ABOUT while it thinks. Either line shows that it is done.
        f.reply(move ? "5,2" : kAbout);
        CHECK(f.sent.back() == "DONE");
        CHECK(f.count("BOARD") == 1);
        CHECK(f.game.isAnalyzing());
        CHECK(f.played.empty());
        f.reply("3,2");
        CHECK(f.played == std::vector<Coord>{{2, 3}});
        CHECK(f.proc.pid() == child);
        CHECK(f.errors.size() == 1);
    }
}

TEST_CASE("PROTO-11: an ABOUT reply ends only the wait that asked for it")
{
    SessionFixture f;
    f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
    f.ctrl.startEngine();
    f.reply(kBanner);
    auto askWhileStopping = [&](int total) {
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        return pump([&]{ return f.count("ABOUT") == total; });
    };

    // The user asked before the search began.
    f.ctrl.sendRawCommand("about");
    f.ctrl.requestEngineMove();
    f.reply(kAbout);
    CHECK(f.game.isAnalyzing());

    // The stopped search ends with its move. The reply trails into the next one.
    REQUIRE(askWhileStopping(1));
    f.reply("5,2");
    CHECK(f.game.isAnalyzing());
    f.reply(kAbout);
    CHECK(f.game.isAnalyzing());

    // Same again, but the next search is stopped too. The first reply may still
    // answer the old question, so it only leads to another one.
    REQUIRE(askWhileStopping(2));
    f.reply("5,2");
    REQUIRE(askWhileStopping(3));
    f.reply(kAbout);
    CHECK_FALSE(f.game.isAnalyzing());
    CHECK(f.count("ABOUT") == 4);
    f.reply(kAbout);
    CHECK(f.game.isAnalyzing());
    CHECK(f.played.empty());
    f.reply("3,2");
    CHECK(f.played == std::vector<Coord>{{2, 3}});

    // A move settles what was asked before its search, so nothing piles up.
    f.ctrl.requestEngineMove();
    REQUIRE(askWhileStopping(5));
    f.reply(kAbout);
    CHECK(f.game.isAnalyzing());
    CHECK(f.count("ABOUT") == 5);

    f.reply("3,2");

    // Nobody waits for an idle engine. Late replies must not make it ask again.
    f.reply("MESSAGE DATABASE REFRESH");
    f.ctrl.sendRawCommand("ABOUT");
    f.ctrl.queryDatabase();
    f.reply("MESSAGE DATABASE DONE");
    f.ctrl.sendRawCommand("ABOUT");
    f.reply(kAbout);
    CHECK(f.count("ABOUT") == 7);
}

TEST_CASE("PROTO-11: no engine with an open database is replaced, however it was opened")
{
    session_test::Files files;
    const auto path = files.dir / "proto11-unstoppable.ext";
    std::ofstream(path) << "capabilities analysis=true can_stop=false\n";
    for (bool raw : {false, true}) {
        CAPTURE(raw);
        SessionFixture f;
        auto cfg = SessionFixture::silent(f.game.engineConfig());
        if (!raw) cfg.protocolProfilePath = session_test::utf8(path);
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        const auto child = f.proc.pid();
        f.reply(kDisposable);
        f.reply("OK");
        if (raw) {
            f.ctrl.sendRawCommand("YXSETDATABASE fixture.db");
            f.ctrl.queryDatabase();
            f.reply("MESSAGE DATABASE REFRESH");
            f.reply("MESSAGE DATABASE DONE");
        } else {
            f.ctrl.database(DatabaseOperation::Select, {}, "fixture.db");
        }
        f.ctrl.requestEngineMove();
        f.ctrl.stopAnalysis();
        CHECK_FALSE(pump([&]{ return f.proc.pid() != child; }, 400));
        CHECK(f.proc.isRunning());
    }
}

TEST_CASE("PROTO-11: a disposable peer is replaced only after it has started and stayed silent")
{
    for (bool basic : {true, false}) {
        CAPTURE(basic);
        const char *request = basic ? "BEGIN" : "BOARD";
        SessionFixture f;
        auto cfg = SessionFixture::silent(f.game.engineConfig());
        if (basic) cfg.protocolProfilePath = "gomocup";
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        const auto child = f.proc.pid();
        f.reply(kDisposable);
        f.reply("MESSAGE loading network");
        f.reply("INFO DEPTH 7");
        f.ctrl.requestEngineMove();
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        // A new child would only have to start all over again.
        CHECK_FALSE(pump([&]{ return f.proc.pid() != child; }, 300));
        CHECK(f.count(request) == 1);
        f.reply("OK");
        REQUIRE(pump([&]{ return f.proc.pid() != child; }));
        CHECK(f.count(request) == 2);
        CHECK(f.game.isAnalyzing());
        CHECK(f.count("ABOUT") == 0);
        const auto replacement = f.proc.pid();
        f.ctrl.stopAnalysis();
        f.reply("OK"); // the replacement has not identified itself
        CHECK_FALSE(pump([&]{ return f.proc.pid() != replacement; }, 250));
    }
}

TEST_CASE("PROTO-11: an expired reply never costs the engine a long command or search")
{
    session_test::Files files;
    const auto path = files.dir / "proto11-long.ext";
    std::ofstream(path) << "command solve name=SOLVE until=custom:solved\n"
                           "parse solved regex=\"^SOLVED$\"\n";
    SessionFixture command, search;
    auto cfg = SessionFixture::silent(command.game.engineConfig());
    cfg.protocolProfilePath = session_test::utf8(path);
    command.game.setEngineConfig(cfg);
    cfg.protocolProfilePath.clear();
    cfg.timeoutTurn = 1;
    search.game.setEngineConfig(cfg);
    for (auto *f : {&command, &search}) {
        f->ctrl.startEngine();
        f->reply(kBanner);
    }
    const auto commandChild = command.proc.pid(), searchChild = search.proc.pid();
    command.ctrl.sendCustomCommand("solve", {});
    command.ctrl.sendRawCommand("NEXT");
    search.ctrl.requestEngineMove();
    REQUIRE(pump([&]{ return command.sent.size() > 1 && search.sent.size() > 2; }, 4500));
    CHECK(command.sent == std::vector<std::string>{"SOLVE", "ABOUT"});
    CHECK(search.sent == std::vector<std::string>{"BOARD", "DONE", "ABOUT"});
    CHECK(search.game.isAnalyzing());

    // Rapfi is idle again and will not send what we were waiting for.
    search.reply(kAbout);
    CHECK_FALSE(search.game.isAnalyzing());
    CHECK(search.errors.size() == 1);

    // Stop reaches a running command. It keeps its place until it ends.
    command.ctrl.stopAnalysis();
    CHECK(command.sent.back() == "STOP");
    CHECK(command.count("NEXT") == 0);
    command.reply("SOLVED");
    CHECK(command.sent.back() == "NEXT");
    CHECK(command.errors.empty());

    // Rapfi can also end one without the reply that its profile waits for.
    command.ctrl.sendCustomCommand("solve", {});
    command.ctrl.stopAnalysis();
    command.ctrl.sendRawCommand("LAST");
    REQUIRE(pump([&]{ return command.sent.back() == "ABOUT"; }));
    command.reply(kAbout);
    if (command.sent.back() == "ABOUT") command.reply(kAbout); // the first question is still open
    CHECK(command.sent.back() == "LAST");
    REQUIRE(command.errors.size() == 1);
    CHECK(command.errors[0].find("profile") != std::string::npos);
    CHECK(command.proc.pid() == commandChild);
    CHECK(search.proc.pid() == searchChild);
}

TEST_CASE("PROTO-11: only the last of many waiting configurations is sent")
{
    SessionFixture f;
    auto cfg = SessionFixture::silent(f.game.engineConfig());
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.reply(kBanner);
    f.ctrl.analyze();
    f.ctrl.stopAnalysis();
    f.ctrl.sendRawCommand("ABOUT");
    for (int threads = 1; threads <= 70; ++threads) {
        cfg.threads = threads;
        f.game.setEngineConfig(cfg);
        f.ctrl.sendConfig();
    }
    f.sent.clear();
    f.reply("5,2");
    CHECK(f.sent.front() == "ABOUT");
    CHECK(f.count("START 15") == 1);
    CHECK(f.count("INFO thread_num 70") == 1);
    CHECK(f.errors.empty());
}

TEST_CASE("ENG-07: a started unidentified peer stays put even if it answers while busy")
{
    for (const char *backend : {"managed", "legacy"}) {
        CAPTURE(backend);
        g_setenv("RANLS_ENGINE_BACKEND", backend, true);
        SessionFixture f;
        g_unsetenv("RANLS_ENGINE_BACKEND");
        f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
        f.ctrl.startEngine();
        const auto pid = f.proc.pid();
        f.reply("OK");
        f.ctrl.sendRawCommand("ABOUT");
        f.ctrl.requestEngineMove();
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        f.reply("name=\"Busy\", version=\"1\"");
        f.reply("INFO DEPTH 9");
        REQUIRE(pump([&]{ return !f.errors.empty(); }));
        CHECK(f.proc.pid() == pid);
        CHECK(f.count("BOARD") == 1);
        f.reply("5,2");
        CHECK(f.played.empty());
        CHECK(f.count("BOARD") == 2);
        f.reply("3,2");
        CHECK(f.played == std::vector<Coord>{{2, 3}});
    }
}

TEST_CASE("ENG-07: conflicting identity invalidates a probe and remains unsafe until reload")
{
    for (const auto *conflict : {"name=\"Other\", version=\"0.44.01\"",
                                 "name=\"Rapfi\", version=\"0.43.02\"",
                                 "name=\"Rapfi\", version=\"0.44.010\"",
                                 "name=\"Other\", name=\"Rapfi\", version=\"0.44.01\"",
                                 "MESSAGE Rapfi 0.44.010 (custom build)",
                                 "MESSAGE Rapfi 0.45.00"}) {
        CAPTURE(conflict);
        SessionFixture f;
        f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
        f.ctrl.startEngine();
        f.reply(kBanner);
        f.ctrl.sendRawCommand("BEGIN");
        f.ctrl.sendRawCommand("STOP");
        f.ctrl.requestEngineMove();
        REQUIRE(pump([&]{ return f.count("ABOUT") == 1; }));
        f.reply(conflict);
        f.reply(kAbout);
        CHECK(f.count("BOARD") == 0);
        f.reply("5,2");
        CHECK(f.played.empty());
        CHECK(f.count("BOARD") == 1);
    }
}

TEST_CASE("ENG-07: unknown, basic and rejected profiles cannot borrow Rapfi ordering")
{
    for (const char *profile : {"", "gomocup", "missing/rapfi.ext"}) {
        CAPTURE(profile);
        const char *request = std::string_view(profile) == "gomocup" ? "BEGIN" : "BOARD";
        SessionFixture f;
        auto cfg = SessionFixture::silent(f.game.engineConfig());
        cfg.protocolProfilePath = profile;
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        f.errors.clear();
        const auto pid = f.proc.pid();
        if (*profile) f.reply(kBanner);
        f.reply("OK");
        f.ctrl.requestEngineMove();
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        REQUIRE(pump([&]{ return !f.errors.empty(); }));
        f.reply(kAbout);
        CHECK(f.proc.pid() == pid);
        CHECK(f.count(request) == 1);
        f.reply("5,2");
        CHECK(f.played.empty());
        CHECK(f.count(request) == 2);
    }
}

TEST_CASE("ENG-07: replay the verified Rapfi releases with ignored probes and delayed extension replies")
{
    session_test::Files files;
    const auto ptc = files.dir / "ask.ptc", ext = files.dir / "ask.ext";
    std::ofstream(ptc) << "ptc_version = 1\nextends = \"gomocup\"\n[[command]]\n"
                          "name = \"identify\"\ngroup = \"info\"\nsend = \"about\"\n";
    std::ofstream(ext) << "command probe name=ABOUT\n";
    for (const char *backend : {"managed", "legacy"}) for (const std::string version : {"0.43.01", "0.43.02", "0.44.01"}) {
        CAPTURE(backend);
        CAPTURE(version);
        const auto build = version + " (clang++ 21.1.8 on Linux SSE41 AVX2 AVX512 BMI2 VNNI)";
        const auto about = "name=\"Rapfi\", version=\"" + build +
            "\", author=\"Rapfi developers (see AUTHORS file)\", country=\"China\"";
        g_setenv("RANLS_ENGINE_BACKEND", backend, true);
        SessionFixture f;
        g_unsetenv("RANLS_ENGINE_BACKEND");
        auto cfg = SessionFixture::silent(f.game.engineConfig());
        const bool managed = std::string_view(backend) == "managed";
        if (managed) cfg.protocolProfilePath = session_test::utf8(ext);
        cfg.protocolExtensionPath = session_test::utf8(ptc);
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        const auto pid = f.proc.pid();
        f.reply("MESSAGE Rapfi " + build);
        f.ctrl.sendRawCommand("AbOuT");
        f.ctrl.sendCustomCommand("identify", {});
        if (managed) f.ctrl.sendCustomCommand("probe", {});
        const size_t old = managed ? 3 : 2;
        REQUIRE(f.sent.size() == old);
        f.ctrl.sendRawCommand("BEGIN");
        f.ctrl.sendRawCommand("STOP");
        f.ctrl.requestEngineMove();
        f.reply("UNKNOWN command");
        CHECK(f.count("BOARD") == 0);
        REQUIRE(pump([&]{ return f.count("ABOUT") >= (managed ? 3 : 2); }));
        for (size_t i = 0; i < old; ++i) {
            f.reply(about);
            CHECK(f.count("BOARD") == 0);
        }
        f.reply(about);
        CHECK(f.count("BOARD") == 1);
        f.reply("3,2");
        CHECK(f.played == std::vector<Coord>{{2, 3}});
        CHECK(f.proc.pid() == pid);
    }
}

TEST_CASE("ENG-07: late ABOUT cannot confer ordering on a new child")
{
    SessionFixture f;
    f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
    f.ctrl.startEngine();
    f.reply(kBanner);
    f.ctrl.sendRawCommand("ABOUT");
    const auto pid = f.proc.pid();
    f.ctrl.reloadEngine();
    REQUIRE(pump([&]{ return f.ctrl.engineState() == EngineController::EngineState::Idle; }));
    REQUIRE(f.proc.pid() != pid);
    f.sent.clear();
    f.errors.clear();
    f.reply(kAbout); // no outstanding question on this child
    f.ctrl.requestEngineMove();
    f.ctrl.stopAnalysis();
    f.ctrl.requestEngineMove();
    REQUIRE(pump([&]{ return !f.errors.empty(); }));
    CHECK(f.count("ABOUT") == 0);
    f.reply(kAbout);
    CHECK(f.count("BOARD") == 1);
    f.reply("5,2");
    CHECK(f.played.empty());
    CHECK(f.count("BOARD") == 2);
}

TEST_CASE("ENG-07: possible databases and identity conflicts bar even a disposable peer")
{
    for (const char *evidence : {"  yxsetdatabase trial.db", "info usedatabase 1", "edit",
                                 "MESSAGE DATABASE LOAD FAILED trial.db", kBanner}) {
        CAPTURE(evidence);
        SessionFixture f;
        f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
        f.ctrl.startEngine();
        const auto pid = f.proc.pid();
        f.reply(kDisposable);
        f.reply("OK");
        const std::string_view line = evidence;
        if (line.starts_with("MESSAGE")) f.reply(evidence);
        else if (line == "edit") f.ctrl.database(DatabaseOperation::Label, {3, 2}, "VC");
        else f.ctrl.sendRawCommand(evidence);
        f.ctrl.requestEngineMove();
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        REQUIRE(pump([&]{ return !f.errors.empty(); }));
        CHECK(f.proc.pid() == pid);
        CHECK(f.count("BOARD") == 1);
        f.reply("5,2");
        CHECK(f.count("BOARD") == 2);
        CHECK(f.played.empty());
        if (line == "edit") CHECK(f.count("YXEDITLABELDATABASE 2,3 VC") == 1);
    }
}

TEST_CASE("ENG-07: an unverified Rapfi patch lacks restricted analysis and cannot end a search with ABOUT")
{
    SessionFixture f;
    f.game.setEngineConfig(SessionFixture::silent(f.game.engineConfig()));
    f.ctrl.startEngine();
    f.reply("MESSAGE Rapfi 0.43.020 (custom)");
    f.ctrl.analyzeMoves({{1, 4}});
    CHECK(f.sent.empty());
    REQUIRE(f.errors.size() == 1);
    f.ctrl.requestEngineMove();
    f.ctrl.stopAnalysis();
    f.ctrl.requestEngineMove();
    REQUIRE(pump([&]{ return f.errors.size() == 2; }));
    CHECK(f.count("ABOUT") == 0);
    f.reply("name=\"Rapfi\", version=\"0.43.020 (custom)\"");
    CHECK(f.count("BOARD") == 1);
    f.reply("5,2");
    CHECK(f.count("BOARD") == 2);
    CHECK(f.played.empty());
}

TEST_CASE("ENG-07: rejected requests create no probe debt and a solicited identity can verify Rapfi")
{
    session_test::Files files;
    const auto ext = files.dir / "extra.ext";
    std::ofstream(ext) << "command probe name=ABOUT args=int\n"
                          "command compute name=COMPUTE until=error\n";
    SessionFixture f;
    auto cfg = SessionFixture::silent(f.game.engineConfig());
    cfg.protocolProfilePath = session_test::utf8(ext);
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.ctrl.sendCustomCommand("probe", {"bad"});
    f.ctrl.sendRawCommand("ABOUT\nEND");
    CHECK(f.sent.empty());
    f.ctrl.sendRawCommand("ABOUT");
    f.reply(kAbout);
    f.ctrl.sendCustomCommand("compute", {});
    REQUIRE(f.sent.back() == "COMPUTE");
    f.ctrl.requestEngineMove();
    f.reply("ERROR unsupported");
    REQUIRE(f.count("BOARD") == 1);
    f.ctrl.stopAnalysis();
    f.ctrl.requestEngineMove();
    REQUIRE(pump([&]{ return f.count("ABOUT") == 2; }));
    f.reply(kAbout);
    CHECK(f.count("BOARD") == 2);
}

TEST_CASE("ENG-07: a stale manual ABOUT cannot satisfy an extension waiting for its own reply")
{
    session_test::Files files;
    const auto ext = files.dir / "probe.ext";
    std::ofstream(ext) << "command probe name=ABOUT until=token:name=\n";
    for (const auto *answer : {kAbout, "name=\"Other\", version=\"2\""}) {
        CAPTURE(answer);
        SessionFixture f;
        auto cfg = SessionFixture::silent(f.game.engineConfig());
        cfg.protocolProfilePath = session_test::utf8(ext);
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        f.ctrl.sendRawCommand("ABOUT");
        f.ctrl.sendCustomCommand("probe", {});
        f.ctrl.requestEngineMove();
        REQUIRE(f.sent == std::vector<std::string>{"ABOUT", "ABOUT"});
        f.reply(answer);
        CHECK(f.count("BOARD") == 0);
        f.reply(answer);
        CHECK(f.count("BOARD") == 1);
        CHECK(f.errors.empty());
    }
}

TEST_CASE("ENG-07: a comment that contains the word about cannot block a profile's own ABOUT")
{
    // Words count as questions wherever they appear in a line. The peer below
    // answers every ABOUT that it is really sent, and nothing else.
    session_test::Files files;
    const auto ext = files.dir / "probe.ext";
    std::ofstream(ext) << "command probe name=ABOUT until=token:name=\n";
    for (const auto *answer : {kAbout, "name=\"Other\", version=\"2\""}) {
        CAPTURE(answer);
        SessionFixture f;
        auto cfg = SessionFixture::silent(f.game.engineConfig());
        cfg.protocolProfilePath = session_test::utf8(ext);
        f.game.setEngineConfig(cfg);
        f.ctrl.startEngine();
        f.ctrl.database(DatabaseOperation::Comment, {3, 2}, "how about this");
        f.ctrl.sendCustomCommand("probe", {});
        f.ctrl.requestEngineMove();
        CHECK(f.count("BOARD") == 0);
        for (int answers = 0; answers < f.count("ABOUT") && answers < 5; ++answers) f.reply(answer);
        CHECK(f.count("BOARD") == 1);
        CHECK(f.errors.empty());
    }
}

TEST_CASE("PROTO-14: the engine can open again after the game went back to an empty board")
{
    session_test::Files files;
    const auto basic = files.dir / "basic.ext";
    std::ofstream(basic) << "capabilities analysis=false can_stop=false\n";
    struct Setup { std::string backend, profile, emptiedBy; };
    for (const auto &setup : {
             Setup{"managed", "", "START RESTART BOARD"}, // Rapfi
             Setup{"legacy", "", "START RESTART BOARD"},
             Setup{"managed", "gomocup", "START RESTART BOARD"},
             Setup{"managed", "gomocup", "RESTART"}, // the official Gomocup example
             Setup{"managed", "gomocup", "START"},   // RESTART is an optional command
             Setup{"managed", session_test::utf8(basic), "RESTART"}}) {
        for (bool newGame : {false, true}) {
            CAPTURE(setup.backend);
            CAPTURE(setup.profile);
            CAPTURE(setup.emptiedBy);
            CAPTURE(newGame);
            g_setenv("RANLS_ENGINE_BACKEND", setup.backend.c_str(), true);
            SessionFixture f;
            g_unsetenv("RANLS_ENGINE_BACKEND");
            const auto configure = [&f](int timeoutTurn) {
                auto cfg = f.game.engineConfig();
                cfg.timeoutTurn = timeoutTurn;
                f.game.setEngineConfig(cfg);
                f.ctrl.sendConfig();
            };
            const auto enginePlays = [&f] {
                const auto before = f.played.size();
                f.ctrl.requestEngineMove();
                return pump([&]{ return f.played.size() > before; }) && f.game.makeMove(f.played.back());
            };
            auto cfg = f.game.engineConfig();
            cfg.engineArguments = "stones " + setup.emptiedBy;
            cfg.protocolProfilePath = setup.profile;
            f.game.setEngineConfig(cfg);
            f.ctrl.startEngine();
            configure(5000);
            REQUIRE(enginePlays());
            configure(1234);
            REQUIRE(f.game.makeMove({8, 3}));
            REQUIRE(enginePlays());

            if (newGame) {
                f.game.newGame(15);
                f.ctrl.sendConfig();
            } else {
                f.game.undoAll();
            }
            f.sent.clear();
            CHECK(enginePlays());
            CHECK(f.played.back() == Coord{0, 0}); // it saw an empty board
            if (setup.profile.empty()) CHECK(f.sent == std::vector<std::string>{"BOARD", "DONE"});
            else CHECK(f.sent == std::vector<std::string>{"RESTART", "START 15",
                "INFO timeout_turn 1234", "INFO timeout_match 0", "INFO rule 0", "BEGIN"});
            // The log also shows what an engine without RESTART says about it.
            CHECK(f.errors == (setup.emptiedBy == "START"
                ? std::vector<std::string>{"UNKNOWN command"} : std::vector<std::string>{}));
        }
    }
}

TEST_CASE("PROTO-14: BEGIN goes out alone unless something may have put stones on the engine's board")
{
    SessionFixture f;
    auto cfg = f.game.engineConfig();
    cfg.engineArguments = "stones RESTART";
    cfg.protocolProfilePath = "gomocup";
    f.game.setEngineConfig(cfg);
    const std::vector<std::string> begin{"BEGIN"};
    const auto opening = [&f] {
        const auto before = f.played.size();
        f.sent.clear();
        f.ctrl.requestEngineMove();
        REQUIRE(pump([&]{ return f.played.size() > before; }));
        CHECK(f.played.back() == Coord{0, 0});
        return f.sent;
    };
    f.ctrl.startEngine();
    f.ctrl.sendConfig();
    f.ctrl.sendRawCommand("about");
    f.game.newGame(15);
    f.ctrl.sendConfig();
    CHECK(opening() == begin);

    // A new process has a new board.
    f.ctrl.reloadEngine();
    REQUIRE(pump([&]{ return f.ctrl.engineState() == EngineController::EngineState::Idle; }));
    CHECK(opening() == begin);

    f.ctrl.reloadEngine();
    REQUIRE(pump([&]{ return f.ctrl.engineState() == EngineController::EngineState::Idle; }));
    f.ctrl.sendRawCommand("TURN 3,3");
    CHECK(opening().front() == "RESTART");
}
