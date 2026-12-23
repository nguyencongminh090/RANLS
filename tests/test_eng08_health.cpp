// ENG-08: an overdue reply is reported separately from the engine's lifecycle,
// and the user can keep waiting, reload or force the engine to stop.
#include "vendor/doctest.h"
#include "engine/engine_controller.h"
#include "session_files.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <vector>

namespace {
using namespace std::chrono_literals;
using State = EngineController::EngineState;
using Health = EngineHealth::State;
using Request = EngineHealth::Request;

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

void settle(std::chrono::milliseconds time = 100ms) { pump([] { return false; }, time); }

constexpr const char *kBanner = "MESSAGE Rapfi 0.44.01 (fixture)";
constexpr const char *kAbout = "name=\"Rapfi\", version=\"0.44.01\", author=\"fixture\"";

// A live child that reads everything and says only what reply() injects.
struct Fixture {
    std::vector<std::string> sent, errors;
    std::vector<State> states;
    std::vector<Coord> played;
    std::vector<EngineHealth> health; // as seen by an observer of the signal
    GameState game{15};
    EngineProcess proc;
    EngineController ctrl{game, proc};

    explicit Fixture(const std::string &arguments = "hold")
    {
        EngineConfig cfg;
        cfg.enginePath = SESSION_PEER_PATH;
        cfg.engineArguments = arguments;
        cfg.stopTimeoutMs = 50;
        game.setEngineConfig(cfg);
        proc.signal_line_sent.connect([this](auto &line) { sent.push_back(line); });
        ctrl.signal_engine_move.connect([this](Coord c) { played.push_back(c); });
        ctrl.signal_state_changed.connect([this](State state) { states.push_back(state); });
        ctrl.signal_health_changed.connect([this] { health.push_back(ctrl.health()); });
        ctrl.signal_engine_output.connect([this](auto type, auto line) {
            if (type == "Error") errors.push_back(line);
        });
    }

    void reply(const std::string &line) { proc.signal_line_received.emit(line); }
    bool reaches(Health state) { return pump([&] { return ctrl.health().state == state; }); }

    // A search that was stopped and never ends. The next one has to wait.
    void stall()
    {
        ctrl.requestEngineMove();
        ctrl.stopAnalysis();
        REQUIRE(reaches(Health::Unresponsive));
    }

    std::vector<Health> seen() const
    {
        std::vector<Health> out;
        for (const auto &entry : health) out.push_back(entry.state);
        return out;
    }

    auto count(const std::string &line) const { return std::count(sent.begin(), sent.end(), line); }
    auto count(State state) const { return std::count(states.begin(), states.end(), state); }
};
}

TEST_CASE("ENG-08: a stop or window close during a reload is the last word")
{
    Fixture f;
    f.ctrl.startEngine();
    f.states.clear();
    bool closed = false;
    f.ctrl.reloadEngine();
    f.ctrl.stopEngine([&] { closed = true; });
    REQUIRE(pump([&] { return closed; }));
    settle();
    CHECK(f.states == std::vector<State>{State::Stopping, State::NotStarted});
    CHECK_FALSE(f.proc.isRunning());

    // The other way round, the reload is.
    f.ctrl.startEngine();
    f.states.clear();
    f.sent.clear();
    f.ctrl.stopEngine();
    f.ctrl.reloadEngine();
    f.ctrl.reloadEngine(); // a second click restarts it only once
    REQUIRE(pump([&] { return f.ctrl.engineState() == State::Idle; }));
    settle();
    CHECK(f.count(State::Starting) == 1);
    CHECK(f.count("START 15") == 1);
}

TEST_CASE("ENG-08: a day of silence costs a bounded number of checks and changes state twice")
{
    std::chrono::steady_clock::time_point now{};
    ReplyWatch watch;
    auto wait = watch.begin(now, 750, true);
    const auto id = watch.id();
    CHECK(watch.state() == Health::Responsive);
    int checks = 0, changes = 0;
    for (auto state = watch.state(); now.time_since_epoch() < 24h; ++checks) {
        now += wait;
        const auto next = watch.expire();
        CHECK(next >= wait);
        CHECK(next <= 30s);
        wait = next;
        if (watch.state() == state) continue;
        ++changes;
        state = watch.state();
        CHECK(state == (changes == 1 ? Health::Delayed : Health::Unresponsive));
        CHECK(watch.waited(now) == (changes == 1 ? 750ms : 2250ms));
    }
    CHECK(changes == 2);
    CHECK(checks > 2800);
    CHECK(checks < 2900); // two each minute
    CHECK(watch.id() == id);

    watch.clear(); // it answered
    CHECK(watch.state() == Health::Responsive);

    // The next request, or the next child, starts from the beginning. A long
    // first deadline does not make the later checks any rarer.
    wait = watch.begin(now, 600000, true);
    CHECK(wait == 10min);
    CHECK(watch.id() != id);
    CHECK(watch.state() == Health::Responsive);
    CHECK(watch.waited(now) == 0ms);
    CHECK(watch.expire() == 30s);
    CHECK(watch.state() == Health::Delayed);

    watch.begin(now, 30000, false);
    for (int i = 0; i < 100; ++i) watch.expire();
    CHECK(watch.state() == Health::Responsive);
}

TEST_CASE("ENG-08: a late reply is Delayed, then Unresponsive, and clears without a crash")
{
    for (const char *backend : {"managed", "legacy"}) {
        CAPTURE(backend);
        g_setenv("RANLS_ENGINE_BACKEND", backend, true);
        Fixture f;
        g_unsetenv("RANLS_ENGINE_BACKEND");
        f.ctrl.startEngine();
        f.reply(kBanner);
        const auto child = f.proc.pid();
        f.ctrl.requestEngineMove();
        f.ctrl.stopAnalysis();
        f.ctrl.requestEngineMove();
        CHECK_FALSE(f.ctrl.health().overdue());
        REQUIRE(f.reaches(Health::Delayed));
        const auto id = f.ctrl.health().id;
        REQUIRE(f.reaches(Health::Unresponsive));
        f.reply("MESSAGE DEPTH 5-9 EV 12"); // output alone is not an answer
        CHECK(f.ctrl.health().state == Health::Unresponsive);
        settle(300ms); // more checks, no more changes
        CHECK(f.ctrl.health().id == id);
        CHECK(f.ctrl.health().request == Request::Stop);
        CHECK(f.ctrl.health().waited >= 400ms);
        CHECK_FALSE(f.ctrl.health().databaseRisk);
        CHECK(f.errors.size() == 1);

        f.reply("5,2");
        CHECK_FALSE(f.ctrl.health().overdue());
        CHECK(f.seen() == std::vector<Health>{Health::Delayed, Health::Unresponsive, Health::Responsive});
        CHECK(f.count(State::Crashed) == 0);
        CHECK(f.proc.pid() == child);
        CHECK(f.played.empty());
        CHECK(f.count("BOARD") == 2); // the waiting request went out once
        f.reply("3,2");
        CHECK(f.played == std::vector<Coord>{{2, 3}});
    }
}

TEST_CASE("ENG-08: an old ABOUT answer does not clear the warning, the current one does")
{
    Fixture f;
    f.ctrl.startEngine();
    f.reply(kBanner);
    f.ctrl.sendRawCommand("ABOUT");
    f.stall();
    f.reply(kAbout);
    CHECK(f.ctrl.health().overdue());
    f.reply(kAbout);
    CHECK_FALSE(f.ctrl.health().overdue());
}

TEST_CASE("ENG-08: thinking without a time limit is never late")
{
    for (const bool raw : {false, true}) {
        CAPTURE(raw);
        Fixture f;
        f.ctrl.startEngine();
        f.reply(kBanner);
        if (raw) f.ctrl.sendRawCommand("YXNBEST 1");
        else f.ctrl.analyze();
        // Raw searches are checked after 30 s. ReplyWatch covers that case.
        settle(300ms);
        CHECK(f.health.empty());
        CHECK_FALSE(f.ctrl.health().overdue());
    }
}

TEST_CASE("ENG-08: idle time and database queries are never late, a profile command is named")
{
    session_test::Files files;
    const auto path = files.dir / "eng08.ext";
    std::ofstream(path) << "command solve name=SOLVE until=custom:solved\n"
                           "parse solved regex=\"^SOLVED$\"\n";
    Fixture f;
    auto cfg = f.game.engineConfig();
    cfg.protocolProfilePath = session_test::utf8(path);
    f.game.setEngineConfig(cfg);
    f.ctrl.startEngine();
    f.reply(kBanner);
    f.reply("MESSAGE DATABASE REFRESH");
    f.ctrl.queryDatabase();
    settle(3300ms); // it is given up after 3 s
    CHECK(f.health.empty());

    f.ctrl.sendCustomCommand("solve", {});
    f.ctrl.stopAnalysis();
    REQUIRE(f.reaches(Health::Delayed));
    CHECK(f.ctrl.health().request == Request::Command);
    CHECK(f.ctrl.health().command == "solve");
    f.reply("SOLVED");
    CHECK_FALSE(f.ctrl.health().overdue());
}

TEST_CASE("ENG-08: a database counts as at risk from its first use until the engine ends")
{
    Fixture f;
    f.ctrl.startEngine();
    f.reply(kBanner);
    f.ctrl.queryDatabase(); // no database answers
    f.stall();
    CHECK_FALSE(f.ctrl.health().databaseRisk);
    f.ctrl.database(DatabaseOperation::Label, {3, 2}, "VC"); // still waiting here
    CHECK(f.ctrl.health().databaseRisk);
    f.reply("5,2");
    f.ctrl.database(DatabaseOperation::Disable);
    f.stall();
    CHECK(f.ctrl.health().databaseRisk);

    f.ctrl.reloadEngine();
    CHECK_FALSE(f.ctrl.health().overdue());
    REQUIRE(pump([&] { return f.ctrl.engineState() == State::Idle; }, 10s));
    f.stall();
    CHECK_FALSE(f.ctrl.health().databaseRisk);
}

TEST_CASE("ENG-08: force stop ends a stuck engine and says what was not sent")
{
    // This one stops reading at STOP, so an orderly stop would have to wait.
    session_test::Files files;
    const auto record = files.dir / "read.log";
    Fixture f("db '" + session_test::utf8(record) + "' hang");
    f.ctrl.startEngine();
    f.ctrl.database(DatabaseOperation::Select, {}, "trial.db");
    settle();
    f.ctrl.requestEngineMove();
    f.ctrl.stopAnalysis();
    f.ctrl.database(DatabaseOperation::Label, {3, 2}, "VC");
    f.ctrl.requestEngineMove();
    REQUIRE(f.reaches(Health::Unresponsive));
    f.errors.clear();
    f.states.clear();
    const auto id = f.ctrl.health().id;
    const auto start = std::chrono::steady_clock::now();
    CHECK(f.ctrl.forceStop(id));
    CHECK_FALSE(f.ctrl.forceStop(id)); // a second click does nothing
    CHECK(f.ctrl.engineState() == State::Stopping);
    CHECK_FALSE(f.ctrl.health().overdue());
    bool closed = false;
    f.ctrl.stopEngine([&] { closed = true; }); // the window closes meanwhile
    REQUIRE(pump([&] { return closed; }));
    CHECK(std::chrono::steady_clock::now() - start < 1s);
    CHECK(f.states == std::vector<State>{State::Stopping, State::NotStarted});
    REQUIRE(f.errors.size() == 2);
    CHECK(f.errors[0] == "Database changes were not sent: label edit");
    CHECK(f.errors[1].starts_with("Engine was force stopped"));

    // Nothing of the old engine reaches a new one.
    f.sent.clear();
    f.ctrl.startEngine();
    f.ctrl.requestEngineMove();
    CHECK(f.sent == std::vector<std::string>{"BOARD", "DONE"});
    CHECK(f.played.empty());
}

TEST_CASE("ENG-08: an action for an earlier request or engine does nothing")
{
    Fixture f;
    f.ctrl.startEngine();
    f.reply(kBanner);
    f.stall();
    const auto old = f.ctrl.health().id;
    f.reply("5,2"); // it recovers just before the click
    CHECK_FALSE(f.ctrl.forceStop(old));
    CHECK_FALSE(f.ctrl.forceStop(0));
    f.stall();
    const auto second = f.ctrl.health().id;
    CHECK(second != old);
    CHECK_FALSE(f.ctrl.forceStop(old));
    f.ctrl.reloadEngine();
    REQUIRE(pump([&] { return f.ctrl.engineState() == State::Idle; }, 10s));
    f.health.clear();
    settle(300ms); // no timer of the old engine is left
    CHECK(f.health.empty());
    f.stall();
    CHECK_FALSE(f.ctrl.forceStop(second));
    CHECK(f.proc.accepting());
}

TEST_CASE("ENG-08: an observer may stop or reload from the health signal")
{
    for (const int action : {0, 1, 2}) for (const auto when : {Health::Delayed, Health::Unresponsive}) {
        CAPTURE(action);
        Fixture f;
        f.ctrl.startEngine();
        f.reply(kBanner);
        bool acted = false;
        f.ctrl.signal_health_changed.connect([&] {
            if (acted || f.ctrl.health().state != when) return;
            acted = true;
            if (action == 0) CHECK(f.ctrl.forceStop(f.ctrl.health().id));
            else if (action == 1) f.ctrl.stopEngine();
            else f.ctrl.reloadEngine();
        });
        f.ctrl.requestEngineMove();
        f.ctrl.stopAnalysis();
        const auto last = action == 2 ? State::Idle : State::NotStarted;
        REQUIRE(pump([&] { return acted && f.ctrl.engineState() == last; }, 10s));
        CHECK(f.health.back().state == Health::Responsive);
        CHECK(f.count(State::Crashed) == 0);
    }
}

TEST_CASE("ENG-08: a slow database load is reported, and the same engine carries on")
{
    session_test::Files files;
    Fixture f("db '" + session_test::utf8(files.dir / "read.log") + "' load=1000");
    f.ctrl.startEngine();
    settle();
    const auto child = f.proc.pid();
    f.ctrl.database(DatabaseOperation::Select, {}, "trial.db");
    f.ctrl.analyze();
    f.ctrl.stopAnalysis();
    REQUIRE(f.reaches(Health::Unresponsive));
    CHECK(f.ctrl.health().databaseRisk);
    REQUIRE(f.reaches(Health::Responsive));
    CHECK(f.count(State::Crashed) == 0);
    CHECK(f.proc.pid() == child);
    CHECK(f.played.empty());
}
