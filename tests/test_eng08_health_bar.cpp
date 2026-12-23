// ENG-08: the bar for a late engine and its three actions, in a real window.
// Links gtkmm; self-skips with no display server.
#include "vendor/doctest.h"

#include "i18n/i18n.h"
#include "main_window.h"
#include "model/settings_storage.h"
#include "session_files.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>

struct RanlsEng08Probe {
    MainWindow &w;
    EngineController &ctrl() { return w.controller_; }
    EngineProcess &proc() { return w.engine_; }
    GameState &game() { return w.gameState_; }
    EngineHealthBar &bar() { return w.healthBar_; }
    BoardView &board() { return w.boardView_; }
    Gtk::Button &wait() { return bar().wait_; }
    Gtk::Button &reload() { return bar().reload_; }
    Gtk::Button &force() { return bar().force_; }
    Gtk::Button &options() { return bar().options_; }
    Gtk::Label &title() { return bar().title_; }
    Gtk::Label &request() { return bar().request_; }
    Gtk::Label &waited() { return bar().waited_; }
    Gtk::Label &risk() { return bar().risk_; }
    Gtk::MessageDialog *prompt() { return w.forcePrompt_.get(); }
    void toggleAnalysis(bool show) { w.onToggleAnalysisPanel(show); }
};

namespace {
using State = EngineController::EngineState;
using Health = EngineHealth::State;

bool pump(const std::function<bool()> &done, int timeoutMs = 10000)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!done()) {
        if (std::chrono::steady_clock::now() > end) return false;
        if (!g_main_context_iteration(nullptr, false)) g_usleep(1000);
    }
    return true;
}

// Settings and layout are stored next to this program. Leave none behind.
struct Clean {
    Clean() { wipe(); }
    ~Clean() { wipe(); i18n::setCatalogLoader(nullptr); i18n::setLanguage("en"); }
    static void wipe()
    {
        std::error_code ignored;
        const auto path = SettingsStorage::settingsFilePath();
        std::filesystem::remove(path, ignored);
        std::filesystem::remove(path.parent_path() / "rapfi-gui.ui", ignored);
    }
};

struct Late {
    Clean clean;
    MainWindow window;
    RanlsEng08Probe p{window};

    explicit Late(bool database = false)
    {
        auto cfg = p.game().engineConfig();
        cfg.enginePath = SESSION_PEER_PATH;
        cfg.engineArguments = "hold";
        cfg.stopTimeoutMs = 50;
        cfg.shutdownTimeoutMs = 300;
        p.game().setEngineConfig(cfg);
        p.ctrl().startEngine();
        reply("MESSAGE Rapfi 0.44.01 (fixture)");
        if (database) p.ctrl().database(DatabaseOperation::Select, {}, "trial.db");
        stall();
    }

    void reply(const std::string &line) { p.proc().signal_line_received.emit(line); }
    void stall()
    {
        p.ctrl().requestEngineMove();
        p.ctrl().stopAnalysis();
        REQUIRE(pump([&] { return p.ctrl().health().state == Health::Unresponsive; }));
    }
    void show()
    {
        window.present();
        REQUIRE(pump([&] { return window.get_mapped() && p.bar().get_mapped(); }, 30000));
    }
    static void click(Gtk::Button &button) { g_signal_emit_by_name(button.gobj(), "clicked"); }
};
}

TEST_CASE("ENG-08: the bar appears for a late engine, waits on request and goes away by itself")
{
    if (!gtk_init_check()) return;
    Late f;
    auto &p = f.p;
    CHECK(p.bar().get_visible());
    CHECK(p.title().get_text() == "The engine is not responding");
    CHECK(p.request().get_text() == "Waiting for the last search to stop");
    CHECK_FALSE(p.risk().get_visible());
    CHECK(pump([&] { return p.waited().get_text() == "1 s"; })); // it counts by itself

    // Waiting keeps the engine and the request behind it.
    p.ctrl().requestEngineMove();
    const auto child = p.proc().pid();
    Late::click(p.wait());
    CHECK(p.bar().get_visible());
    CHECK_FALSE(p.force().get_visible());
    CHECK(p.options().get_visible());
    pump([] { return false; }, 1200); // a later tick does not reopen it
    CHECK_FALSE(p.force().get_visible());
    Late::click(p.options());
    CHECK(p.force().get_visible());

    f.reply("5,2");
    CHECK_FALSE(p.bar().get_visible());
    CHECK(p.proc().pid() == child);
    CHECK(p.ctrl().engineState() == State::Analyzing);
    CHECK(p.game().currentPath().empty());
    f.reply("3,2");
    CHECK(p.game().currentPath() == std::vector<Coord>{{2, 3}});

    // The next late request offers everything again.
    f.stall();
    CHECK(p.force().get_visible());
}

TEST_CASE("ENG-08: a choice to wait is asked again once, when the delay gets worse")
{
    if (!gtk_init_check()) return;
    EngineHealth now;
    EngineHealthBar bar([&] { return now; });
    now.state = Health::Delayed;
    now.request = EngineHealth::Request::Command;
    now.command = "solve";
    now.waited = std::chrono::seconds(125);
    now.id = 7;
    std::vector<Gtk::Button *> buttons;
    for (auto *child = bar.get_first_child(); child; child = child->get_next_sibling())
        if (auto *button = dynamic_cast<Gtk::Button *>(child)) buttons.push_back(button);
    REQUIRE(buttons.size() == 4); // wait, reload, force stop, options
    bar.sync();
    CHECK(buttons[2]->get_visible());
    Late::click(*buttons[0]);
    CHECK_FALSE(buttons[2]->get_visible());
    now.state = Health::Unresponsive;
    bar.sync();
    CHECK(buttons[2]->get_visible());
    uint64_t reloaded = 0;
    bar.signal_reload.connect([&](uint64_t id) { reloaded = id; });
    Late::click(*buttons[1]);
    CHECK(reloaded == 7);
}

TEST_CASE("ENG-08: without a database, force stop needs no question, and reload starts again once")
{
    if (!gtk_init_check()) return;
    Late f;
    auto &p = f.p;
    const auto old = p.proc().pid();
    int starts = 0;
    p.ctrl().signal_state_changed.connect([&](State state) { starts += state == State::Starting; });
    Late::click(p.reload());
    Late::click(p.reload());
    CHECK_FALSE(p.bar().get_visible());
    REQUIRE(pump([&] { return p.ctrl().engineState() == State::Idle; }));
    CHECK(starts == 1);
    CHECK(p.proc().pid() != old);

    auto match = p.game().matchConfig();
    f.stall();
    match.enginePlays = EnginePlaysSide::White;
    p.game().setMatchConfig(match);
    Late::click(p.force());
    CHECK(p.prompt() == nullptr);
    CHECK_FALSE(p.bar().get_visible());
    REQUIRE(pump([&] { return p.ctrl().engineState() == State::NotStarted; }));
    CHECK(p.game().matchConfig().enginePlays == EnginePlaysSide::Off);
    p.ctrl().startEngine();
    CHECK(p.ctrl().engineState() == State::Idle);
}

TEST_CASE("ENG-08: with a database, force stop asks first and rechecks the engine")
{
    if (!gtk_init_check()) return;
    Late f(true);
    auto &p = f.p;
    const auto child = p.proc().pid();
    CHECK(p.risk().get_visible());

    Late::click(p.force());
    REQUIRE(p.prompt());
    CHECK(p.proc().accepting());
    p.prompt()->response(static_cast<int>(Gtk::ResponseType::NO));
    CHECK(p.prompt() == nullptr);
    CHECK(p.ctrl().health().overdue());

    // The engine answers while the question is open.
    Late::click(p.force());
    REQUIRE(p.prompt());
    f.reply("5,2");
    CHECK(p.prompt() == nullptr);
    CHECK(p.proc().pid() == child);

    // So does a stop from elsewhere, such as closing the window.
    f.stall();
    Late::click(p.force());
    REQUIRE(p.prompt());
    p.ctrl().reloadEngine();
    CHECK(p.prompt() == nullptr);
    REQUIRE(pump([&] { return p.ctrl().engineState() == State::Idle; }));

    p.ctrl().database(DatabaseOperation::Select, {}, "trial.db");
    f.stall();
    Late::click(p.force());
    REQUIRE(p.prompt());
    p.prompt()->response(static_cast<int>(Gtk::ResponseType::YES));
    CHECK(p.ctrl().engineState() == State::Stopping);
    REQUIRE(pump([&] { return p.ctrl().engineState() == State::NotStarted; }));
    CHECK(p.prompt() == nullptr);
}

TEST_CASE("ENG-08: keyboard order, focus after recovery and room in a narrow window")
{
    if (!gtk_init_check()) return;
    std::ifstream in(I18N_VI_PATH, std::ios::binary);
    const std::string vi((std::istreambuf_iterator<char>(in)), {});
    Late f(true);
    auto &p = f.p;
    p.bar().set_visible(false);
    const auto minimum = [&] {
        int min, natural, a, b;
        f.window.get_child()->measure(Gtk::Orientation::HORIZONTAL, -1, min, natural, a, b);
        return min;
    };
    p.toggleAnalysis(false);
    const int without = minimum();
    p.bar().set_visible(true);
    CHECK(minimum() <= std::max(without, 600));

    f.show();
    CHECK(f.window.get_focus() != &p.wait()); // it does not take the focus
    p.wait().grab_focus();
    for (auto *next : {&p.reload(), &p.force()}) {
        CHECK(f.window.child_focus(Gtk::DirectionType::TAB_FORWARD));
        CHECK(f.window.get_focus() == next);
    }
    f.reply("5,2");
    CHECK_FALSE(p.bar().get_visible());
    CHECK(p.board().is_ancestor(f.window));
    auto *focus = f.window.get_focus();
    REQUIRE(focus);
    CHECK((focus == &p.board() || focus->is_ancestor(p.board())));

    i18n::setCatalogLoader([&](std::string_view code) { return code == "vi" ? vi : std::string(); });
    f.stall();
    REQUIRE(f.window.applyLanguage("vi"));
    CHECK(p.title().get_text() == "Engine không phản hồi");
    CHECK(p.force().get_label() == "Buộc dừng");
    CHECK(minimum() <= std::max(without, 600));
    Late::click(p.force());
    REQUIRE(p.prompt());
    CHECK(p.prompt()->property_text().get_value() == "Buộc engine dừng lại?");
    p.prompt()->response(static_cast<int>(Gtk::ResponseType::NO));
}
