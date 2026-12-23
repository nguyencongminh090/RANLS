// ENG-04: after END both output pipes are still read, so a child that has more
// to say finishes instead of blocking until it is force-killed.
#include "vendor/doctest.h"
#include "engine/engine_process.h"
#include "session_files.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace std::chrono_literals;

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

// Ticks at the priority GTK redraws at, so a flood that would freeze the
// window also stops the count.
struct Heartbeat {
    int beats = 0;
    sigc::connection timer = Glib::signal_timeout().connect(
        [this] { ++beats; return true; }, 10, G_PRIORITY_HIGH_IDLE + 20);
    ~Heartbeat() { timer.disconnect(); }
};

struct Child {
    std::unique_ptr<EngineProcess> proc = std::make_unique<EngineProcess>();
    std::vector<std::string> lines, errors;
    int deaths = 0, completions = 0;

    Child()
    {
        proc->signal_line_received.connect([this](auto &line) { lines.push_back(line); });
        proc->signal_error_received.connect([this](auto &line) { errors.push_back(line); });
        proc->signal_process_died.connect([this] { ++deaths; });
    }
    void send(std::initializer_list<std::string_view> block)
    {
        REQUIRE(proc->writeLines(std::vector<std::string_view>(block)));
    }
    void stop() { proc->stopAsync([this] { ++completions; }); }
    void forget() { lines.clear(); errors.clear(); }
    bool greeted(const std::string &streams) const
    {
        return (streams == "err" || lines.size() >= 2) && (streams == "out" || errors.size() >= 2);
    }
};
} // namespace

TEST_CASE("ENG-04: a child writing after END finishes on its own")
{
    for (const std::string streams : {"out", "err", "both"}) {
        CAPTURE(streams);
        session_test::Files files;
        const auto marker = files.dir / "finished";
        Child child;
        REQUIRE(child.proc->start(SESSION_PEER_PATH, {"drain", streams, session_test::utf8(marker)}));
        REQUIRE(pump([&] { return child.greeted(streams); }));
        child.forget();
        child.send({"END"});
        child.stop();
        REQUIRE(pump([&] { return child.completions > 0; }));
        settle();
        CHECK(std::filesystem::exists(marker));
        CHECK(child.completions == 1);
        CHECK(child.deaths == 0);
        CHECK(child.lines.empty());
        CHECK(child.errors.empty());
    }
}

TEST_CASE("ENG-04: stopping from a line observer keeps that stream drained")
{
    for (const std::string streams : {"out", "err"}) {
        CAPTURE(streams);
        session_test::Files files;
        const auto marker = files.dir / "finished";
        Child child;
        auto &signal = streams == "out" ? child.proc->signal_line_received
                                        : child.proc->signal_error_received;
        signal.connect([&](auto &line) {
            if (line != "ready") return;
            child.send({"END"});
            child.stop();
        });
        REQUIRE(child.proc->start(SESSION_PEER_PATH, {"drain", streams, session_test::utf8(marker)}));
        REQUIRE(pump([&] { return child.completions > 0; }));
        settle();
        CHECK(std::filesystem::exists(marker));
        CHECK(child.completions == 1);
        CHECK(child.lines.size() + child.errors.size() == 1); // "second" came in the same chunk
    }
}

TEST_CASE("ENG-04: a child ignoring END is still killed while the loop keeps running")
{
    Child child;
    REQUIRE(child.proc->start(SESSION_PEER_PATH, {"forever"}));
    REQUIRE(pump([&] { return child.greeted("both"); }));
    child.forget();
    child.send({"END"});
    Heartbeat heart;
    const auto begin = std::chrono::steady_clock::now();
    child.stop();
    REQUIRE(pump([&] { return child.completions > 0; }, 6s));
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    settle();
    CHECK(elapsed >= 1900ms);
    CHECK(elapsed < 5s);
    CHECK(heart.beats > 50);
    CHECK(child.completions == 1);
    CHECK(child.deaths == 0);
    CHECK(child.lines.empty());
    CHECK(child.errors.empty());
}

TEST_CASE("ENG-04: reload and destruction during a drain are safe")
{
    const std::string payload(600000, 'p'); // stays queued: the peer stops reading at END
    for (const bool reload : {true, false}) {
        CAPTURE(reload);
        Child child;
        REQUIRE(child.proc->start(SESSION_PEER_PATH, {"forever"}));
        REQUIRE(pump([&] { return child.greeted("both"); }));
        child.send({"END", payload});
        child.stop();
        pump([] { return false; }, 100ms);
        child.forget();
        if (reload) {
            REQUIRE(child.proc->start(SESSION_PEER_PATH));
            child.send({"BEGIN"});
            REQUIRE(pump([&] { return !child.lines.empty(); }));
        } else {
            child.proc.reset();
        }
        settle();
        CHECK(child.lines == (reload ? std::vector<std::string>{"3,2"} : std::vector<std::string>{}));
        CHECK(child.errors.empty());
        CHECK(child.deaths == 0);
    }
}
