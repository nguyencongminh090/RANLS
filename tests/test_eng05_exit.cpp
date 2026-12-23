// ENG-05: every child is waited for, and each exit is reported once with its cause.
#include "vendor/doctest.h"
#include "engine/engine_controller.h"
#include "session_files.h"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace std::chrono_literals;
using State = EngineController::EngineState;

template<class Predicate>
bool pump(Predicate done, std::chrono::milliseconds limit = 10s)
{
    const auto end = std::chrono::steady_clock::now() + limit;
    while (!done()) {
        if (std::chrono::steady_clock::now() > end) return false;
        if (!g_main_context_iteration(nullptr, false)) g_usleep(1000);
    }
    return true;
}

void settle() { pump([] { return false; }, 300ms); }

struct Child {
    std::unique_ptr<EngineProcess> proc = std::make_unique<EngineProcess>();
    std::vector<std::string> lines, errors;
    int deaths = 0;

    Child()
    {
        proc->signal_line_received.connect([this](auto &line) { lines.push_back(line); });
        proc->signal_error_received.connect([this](auto &line) { errors.push_back(line); });
        proc->signal_process_died.connect([this] { ++deaths; });
    }
    bool start(const std::vector<std::string> &args = {}) { return proc->start(SESSION_PEER_PATH, args); }
    const EngineExitInfo &exit() const { return proc->lastExit().value(); }
    void send(std::initializer_list<std::string_view> block)
    {
        REQUIRE(proc->writeLines(std::vector<std::string_view>(block)));
    }
};

// A controller on a real peer, counting what the user would see.
struct Session {
    GameState game{15};
    EngineProcess proc;
    std::unique_ptr<EngineController> ctrl = std::make_unique<EngineController>(game, proc);
    std::vector<State> states;
    std::vector<Coord> played;
    std::vector<std::string> log;

    explicit Session(const std::string &arguments = {})
    {
        use(arguments);
        ctrl->signal_state_changed.connect([this](State state) { states.push_back(state); });
        ctrl->signal_engine_move.connect([this](Coord move) { played.push_back(move); });
        ctrl->signal_engine_output.connect([this](auto type, auto line) {
            if (type == "Error") log.push_back(line);
        });
    }
    void use(const std::string &arguments)
    {
        auto config = game.engineConfig();
        config.enginePath = SESSION_PEER_PATH;
        config.engineArguments = arguments;
        game.setEngineConfig(config);
    }
    auto count(State state) const { return std::count(states.begin(), states.end(), state); }
    bool logged(const std::string &text) const
    {
        return std::ranges::any_of(log, [&](auto &line) { return line.find(text) != line.npos; });
    }
};

std::string quoted(const std::filesystem::path &path) { return "'" + session_test::utf8(path) + "'"; }
} // namespace

TEST_CASE("ENG-05: a child that closes its output still finishes its cleanup")
{
    session_test::Files files;
    const auto marker = files.dir / "cleaned";
    Child child;
    REQUIRE(child.start({"linger", session_test::utf8(marker)}));
    REQUIRE(pump([&] { return child.deaths > 0; }));
    settle();
    CHECK(std::filesystem::exists(marker));
    CHECK(child.deaths == 1);
    CHECK(child.lines == std::vector<std::string>{"ready"});
}

TEST_CASE("ENG-05: a failed write does not discard the reply still on its way")
{
    Child child;
    REQUIRE(child.start({"lastword"}));
    REQUIRE(pump([&] { return !child.lines.empty(); }));
    const std::string payload(600000, 'p');
    const std::string_view block[] = {payload};
    REQUIRE(child.proc->writeLines(block));
    REQUIRE(pump([&] { return child.deaths > 0; }));
    settle();
    CHECK(child.lines == std::vector<std::string>{"ready", "5,2", "part"});
    CHECK(child.deaths == 1);
}

#ifndef _WIN32
TEST_CASE("ENG-05: a descendant holding the pipes does not withhold the exit or the last line")
{
    Child child;
    REQUIRE(child.start({"orphan"}));
    REQUIRE(pump([&] { return child.deaths > 0; }, 2000ms));
    CHECK(child.lines == std::vector<std::string>{"5,2", "part"});
    CHECK(child.deaths == 1);
}
#endif

TEST_CASE("ENG-05: an unexpected exit reports the code, zero included, once")
{
    for (const int code : {0, 7}) {
        CAPTURE(code);
        Child child;
        REQUIRE(child.start({"exit", std::to_string(code)}));
        REQUIRE(pump([&] { return child.deaths > 0; }));
        settle();
        CHECK(child.deaths == 1);
        CHECK_FALSE(child.proc->isRunning());
        CHECK_FALSE(child.proc->accepting());
        CHECK(child.exit().exitCode == code);
        CHECK_FALSE(child.exit().requested);
        CHECK(child.exit().forced == EngineExitInfo::Forced::None);
        CHECK(child.errors.empty());
        CHECK(describe(child.exit()) ==
              "Engine exited unexpectedly (exit code " + std::to_string(code) + ")");
    }
}

#ifndef _WIN32
TEST_CASE("ENG-05: external termination reports the signal")
{
    Child child;
    REQUIRE(child.start({"signal"}));
    REQUIRE(pump([&] { return child.deaths > 0; }));
    CHECK(child.exit().termSignal == SIGTERM);
    CHECK_FALSE(child.exit().exitCode);
    CHECK(child.exit().forced == EngineExitInfo::Forced::None);
    CHECK(describe(child.exit()) ==
          "Engine crashed or was killed (signal " + std::to_string(SIGTERM) + ")");
}
#endif

TEST_CASE("ENG-05: a child that stays with unusable pipes is terminated after a bounded wait")
{
    Child child;
    REQUIRE(child.start({"deaf"}));
    REQUIRE(pump([&] { return !child.proc->accepting(); }));
    CHECK(child.proc->isRunning()); // the exit is still to come
    const std::string_view block[] = {"BEGIN"};
    CHECK_FALSE(child.proc->writeLines(block));
    const auto begin = std::chrono::steady_clock::now();
    REQUIRE(pump([&] { return child.deaths > 0; }, 6s));
    CHECK(std::chrono::steady_clock::now() - begin >= 1800ms);
    settle();
    CHECK(child.deaths == 1);
    CHECK(child.exit().forced == EngineExitInfo::Forced::TransportFailure);
    CHECK_FALSE(child.exit().clean());
}

TEST_CASE("ENG-05: an endless line is terminated at once")
{
    Child child;
    REQUIRE(child.start({"forever"}));
    REQUIRE(pump([&] { return !child.lines.empty(); }));
    child.send({"END"});
    REQUIRE(pump([&] { return child.deaths > 0; }, 1500ms));
    settle();
    CHECK(child.deaths == 1);
    CHECK(child.exit().forced == EngineExitInfo::Forced::TransportFailure);
    CHECK(child.exit().ioError == "Engine output line exceeds 1 MiB");
}

TEST_CASE("ENG-05: closing stderr alone is not an exit")
{
    Child child;
    REQUIRE(child.start({"noerr"}));
    child.send({"hello"});
    REQUIRE(pump([&] { return !child.lines.empty(); }));
    settle();
    CHECK(child.proc->accepting());
    CHECK(child.deaths == 0);
    CHECK_FALSE(child.proc->lastExit());
}

TEST_CASE("ENG-05: a requested stop is clean and delivers nothing")
{
    Child child;
    REQUIRE(child.start({"exit", "0"}));
    int completions = 0;
    child.proc->stopAsync([&] { ++completions; });
    REQUIRE(pump([&] { return completions > 0; }));
    CHECK(child.exit().requested);
    CHECK(child.exit().clean());
    CHECK(child.deaths == 0);
#ifndef _WIN32
    Child orphan; // a partial line waits behind a descendant
    REQUIRE(orphan.start({"orphan"}));
    orphan.proc->stopAsync([&] { ++completions; });
    REQUIRE(pump([&] { return completions > 1; }));
    settle();
    CHECK(orphan.lines.empty());
    CHECK(orphan.deaths == 0);
#endif
}

TEST_CASE("ENG-05: repeated stops share one wait and all complete once")
{
    Child child;
    REQUIRE(child.start({"blocked"}));
    int first = 0, second = 0;
    child.proc->stopAsync([&] { ++first; });
    child.proc->stopAsync([&] { ++second; });
    CHECK(first + second == 0);
    REQUIRE(pump([&] { return second > 0; }, 6s));
    settle();
    CHECK(first == 1);
    CHECK(second == 1);
    CHECK(child.exit().forced == EngineExitInfo::Forced::StopTimeout);
    CHECK(describe(child.exit()).starts_with("Engine did not exit in time"));
}

TEST_CASE("ENG-05: replacing a stopping child does not lose its completion")
{
    for (const bool restart : {true, false}) {
        CAPTURE(restart);
        Child child;
        REQUIRE(child.start({"blocked"}));
        int completions = 0;
        child.proc->stopAsync([&] { ++completions; });
        if (restart) REQUIRE(child.start());
        else child.proc->stop();
        CHECK(completions == 0);
        REQUIRE(pump([&] { return completions > 0; }, 1500ms));
        settle();
        CHECK(completions == 1);
        CHECK(child.deaths == 0);
        CHECK(child.proc->isRunning() == restart);
    }
}

TEST_CASE("ENG-05: a stop timeout that races a natural exit reports the exit")
{
    Child child;
    REQUIRE(child.start());
    child.send({"END"});
    int completions = 0;
    child.proc->stopAsync([&] { ++completions; });
    g_usleep(2200 * 1000); // the child has left and the deadline has passed
    REQUIRE(pump([&] { return completions > 0; }));
    CHECK(child.exit().exitCode == 0);
#ifndef _WIN32
    CHECK(child.exit().clean());
#endif
}

TEST_CASE("ENG-05: a failed wait is recorded without inventing a status")
{
    Child child;
    REQUIRE(child.start());
    child.proc->cancelWait();
    REQUIRE(pump([&] { return child.deaths > 0; }));
    settle();
    CHECK(child.deaths == 1);
    CHECK_FALSE(child.exit().waitError.empty());
    CHECK_FALSE(child.exit().exitCode);
    CHECK_FALSE(child.exit().termSignal);
    CHECK(describe(child.exit()).starts_with("Engine exit status is unavailable"));
}

TEST_CASE("ENG-05: deleting the process from its death signal is safe")
{
    Child child;
    REQUIRE(child.start({"exit", "0"}));
    child.proc->signal_process_died.connect([&] { child.proc.reset(); });
    REQUIRE(pump([&] { return !child.proc; }));
    settle();
    CHECK(child.deaths == 1);
}

TEST_CASE("ENG-05: a move sent on the way out is played once and the cause is logged")
{
    Session s("finalmove");
    s.ctrl->startEngine();
    s.ctrl->requestEngineMove();
    REQUIRE(pump([&] { return s.ctrl->engineState() == State::Crashed; }));
    settle();
    CHECK(s.played == std::vector<Coord>{{2, 3}});
    CHECK(s.count(State::Crashed) == 1);
    CHECK(s.logged("Engine exited unexpectedly (exit code 0)"));
}

TEST_CASE("ENG-05: commands during a child's cleanup neither kill it nor report twice")
{
    session_test::Files files;
    const auto marker = files.dir / "cleaned";
    Session s("linger " + quoted(marker));
    s.ctrl->startEngine();
    s.ctrl->analyze();
    REQUIRE(pump([&] { return !s.proc.accepting(); }));
    s.game.makeMove({7, 7}); // stops the search on the old position
    s.ctrl->sendConfig();
    s.ctrl->analyze();
    s.ctrl->requestEngineMove();
    s.ctrl->queryDatabase();
    s.ctrl->stopAnalysis();
    REQUIRE(pump([&] { return s.ctrl->engineState() == State::Crashed; }));
    settle();
    CHECK(std::filesystem::exists(marker));
    CHECK(s.count(State::Crashed) == 1);
    CHECK(s.played.empty());
    CHECK(s.log.size() == 1);
    CHECK(s.logged("Engine exited unexpectedly (exit code 3)"));
}

TEST_CASE("ENG-05: stopping during a child's cleanup lets it finish")
{
    session_test::Files files;
    const auto marker = files.dir / "cleaned";
    Session s("linger " + quoted(marker));
    s.ctrl->startEngine();
    REQUIRE(pump([&] { return !s.proc.accepting(); }));
    int completions = 0;
    s.ctrl->stopEngine([&] { ++completions; });
    CHECK(s.ctrl->engineState() == State::Stopping);
    REQUIRE(pump([&] { return completions > 0; }));
    settle();
    CHECK(std::filesystem::exists(marker));
    CHECK(completions == 1);
    CHECK(s.ctrl->engineState() == State::NotStarted);
    CHECK(s.count(State::Crashed) == 0);
    CHECK(s.logged("Engine exited (exit code 3)"));
}

TEST_CASE("ENG-05: a forced stop is logged and a clean one is not")
{
    for (const std::string mode : {"hold", "blocked"}) {
        CAPTURE(mode);
        Session s(mode);
        s.ctrl->startEngine();
        int completions = 0;
        s.ctrl->stopEngine([&] { ++completions; });
        REQUIRE(pump([&] { return completions > 0; }, 6s));
        CHECK(s.ctrl->engineState() == State::NotStarted);
        CHECK(s.logged("Engine did not exit in time") == (mode == "blocked"));
        CHECK(s.log.size() == (mode == "blocked" ? 1 : 0));
    }
}

TEST_CASE("ENG-05: a restart from the crash notification keeps the new engine")
{
    Session s("exit 5");
    s.ctrl->signal_state_changed.connect([&](State state) {
        if (state != State::Crashed) return;
        s.use("hold");
        s.ctrl->startEngine();
    });
    s.ctrl->startEngine();
    REQUIRE(pump([&] { return s.count(State::Idle) == 2; }));
    settle();
    CHECK(s.ctrl->engineState() == State::Idle);
    CHECK(s.proc.accepting());
    CHECK(s.count(State::Crashed) == 1);
}

TEST_CASE("ENG-05: a hundred reloads lose no completion and repeat no transition")
{
    Session s("hold");
    s.ctrl->startEngine();
    int completions = 0;
    for (int i = 0; i < 100; ++i) {
        CAPTURE(i);
        s.states.clear();
        s.ctrl->stopEngine([&] { ++completions; });
        s.ctrl->stopEngine([&] { ++completions; s.ctrl->startEngine(); });
        REQUIRE(pump([&] { return completions == 2 * (i + 1) && s.ctrl->engineState() == State::Idle; }));
        REQUIRE(s.states == std::vector<State>{State::Stopping, State::NotStarted,
                                               State::Starting, State::Idle});
    }
    CHECK(s.log.empty());
    CHECK(s.proc.accepting());
}

TEST_CASE("ENG-05: deleting the controller inside a completion is safe")
{
    Session s("hold");
    s.ctrl->startEngine();
    int completions = 0;
    s.ctrl->stopEngine([&] { ++completions; s.ctrl.reset(); });
    REQUIRE(pump([&] { return !s.ctrl; }));
    settle();
    CHECK(completions == 1);
}

TEST_CASE("ENG-05: a reload from an exit log line is not undone by the old exit")
{
    // The raw I/O error comes before the exit is reported, the summary after.
    for (const std::string trigger : {"stderr: ", "Engine exited unexpectedly"}) {
        CAPTURE(trigger);
        Session s("lastword");
        bool reloaded = false, ready = false;
        s.proc.signal_line_received.connect([&](auto &line) { ready = ready || line == "ready"; });
        s.ctrl->signal_engine_output.connect([&](auto, auto line) {
            if (reloaded || !line.starts_with(trigger)) return;
            reloaded = true;
            s.use("hold");
            s.ctrl->reloadEngine();
        });
        s.ctrl->startEngine();
        REQUIRE(pump([&] { return ready; }));
        const std::string payload(600000, 'p');
        const std::string_view block[] = {payload};
        REQUIRE(s.proc.writeLines(block));
        REQUIRE(pump([&] { return reloaded; }));
        settle();
        CHECK(s.ctrl->engineState() == State::Idle);
        CHECK(s.ctrl->isRunning());
        CHECK(s.count(State::Crashed) == 0);
    }
}

TEST_CASE("ENG-05: commands are refused as soon as the engine stops taking input")
{
    Session s("deaf");
    s.ctrl->startEngine();
    REQUIRE(s.ctrl->isRunning());
    REQUIRE(pump([&] { return !s.ctrl->isRunning(); }));
    CHECK(s.proc.isRunning()); // the exit is still to come
    CHECK(s.count(State::Crashed) == 0);
}
