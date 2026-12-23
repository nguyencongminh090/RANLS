#include "vendor/doctest.h"
#include "engine/engine_controller.h"

#include <algorithm>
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
    std::vector<std::string> sent, received, diagnostics, errors;
    std::vector<Coord> played;
    GameState game;
    EngineProcess proc;
    EngineController ctrl{game, proc};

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
            if (type == "Error") errors.push_back(line);
        });
    }
};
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
