#include "vendor/doctest.h"

#include "main_window.h"
#include "model/settings_storage.h"
#include "ui/analysis_panel.h"
#include "ui/board_view.h"
#include "ui/ui_preferences.h"

#include <fstream>

struct RanlsUir02Probe {
    static bool running(BoardView &board) { return board.clock_.running(); }
    static const auto &marks(BoardView &board) { return board.overlayAnim_.shown(); }
    static auto &banner(AnalysisPanel &panel) { return panel.crashBannerRevealer_; }
    static bool running(AnalysisPanel &panel) { return panel.bannerClock_.running(); }
    static bool running(WinGraphView &graph) { return graph.clock_.running(); }
};

namespace {

using Probe = RanlsUir02Probe;
struct Animations {
    Glib::RefPtr<Gtk::Settings> settings = Gtk::Settings::get_default();
    bool saved = settings->property_gtk_enable_animations().get_value();
    void set(bool enabled) { settings->property_gtk_enable_animations() = enabled; }
    ~Animations() { set(saved); }
};

bool pumpUntil(const std::function<bool()> &done)
{
    const auto deadline = g_get_monotonic_time() + 2000000;
    while (!done() && g_get_monotonic_time() < deadline) {
        g_main_context_iteration(nullptr, FALSE);
        g_usleep(1000);
    }
    return done();
}

} // namespace

TEST_CASE("UIR-02: disabled startup and mid-flight changes snap PROTO-09 without another update")
{
    if (!gtk_init_check()) return;
    Animations animations;
    animations.set(false);
    GameState game(15);
    BoardViewModel model(game);
    model.update();
    Gtk::Window window;
    BoardView board(model);
    window.set_child(board);
    window.present();
    REQUIRE(pumpUntil([&] { return board.get_mapped(); }));

    using Mark = BoardViewModel::SearchOverlayMark;
    const Coord cell{7, 7};
    model.searchOverlay = {{cell, Mark::Kind::Tag, "50%", 0.5, true}};
    board.queueRedraw();
    REQUIRE(Probe::marks(board).size() == 1);
    CHECK(Probe::marks(board).front().alpha == 1);
    CHECK_FALSE(Probe::running(board));

    animations.set(true);
    model.searchOverlay.front().winrate = 0.8;
    board.queueRedraw();
    REQUIRE(Probe::running(board));
    animations.set(false);
    CHECK_FALSE(Probe::running(board));
    CHECK(Probe::marks(board).front().label == "80%");

    animations.set(true);
    model.searchOverlay.front().winrate = 0.2;
    board.queueRedraw();
    REQUIRE(Probe::running(board));
    board.setReducedMotion(true);
    CHECK_FALSE(Probe::running(board));
    CHECK(Probe::marks(board).front().label == "20%");
    board.setReducedMotion(false);
    game.makeMove(cell);
    model.update();
    board.queueRedraw();
    CHECK(Probe::marks(board).empty());
    CHECK(pumpUntil([&] { return !Probe::running(board); }));
}

TEST_CASE("UIR-02: notice reversal, graph updates and disabling motion commit the target")
{
    if (!gtk_init_check()) return;
    Animations animations;
    animations.set(true);
    GameState game(15);
    Gtk::Window window;
    AnalysisPanel panel(game);
    window.set_child(panel);
    window.present();
    auto &graph = panel.winGraph();
    REQUIRE(pumpUntil([&] { return graph.get_mapped(); }));
    auto &banner = Probe::banner(panel);
    CHECK_FALSE(banner.get_visible());
    panel.showInfoBanner("Test");
    CHECK(banner.get_visible());
    CHECK(Probe::running(panel));
    CHECK(banner.get_reveal_child());
    REQUIRE(pumpUntil([&] { return banner.get_opacity() > 0; }));
    panel.hideEngineCrashBanner();
    CHECK_FALSE(banner.get_sensitive());
    CHECK_FALSE(banner.get_can_target());
    panel.showInfoBanner("Replacement");
    CHECK(banner.get_sensitive());
    CHECK(banner.get_can_target());
    graph.setData({0.5, 0.6}, {}, 1, WinGraphMode::BothSide);
    REQUIRE(Probe::running(graph));
    panel.setReducedMotion(true);
    CHECK_FALSE(Probe::running(panel));
    CHECK_FALSE(Probe::running(graph));
    CHECK(banner.get_opacity() == 1);
    panel.hideEngineCrashBanner();
    CHECK_FALSE(banner.get_reveal_child());
    CHECK_FALSE(banner.get_visible());
    panel.setReducedMotion(false);
    graph.setData({0.5, 0.6}, {}, 1, WinGraphMode::BothSide);
    CHECK_FALSE(Probe::running(graph));
    graph.setData({0.5, 0.7}, {}, 1, WinGraphMode::BothSide);
    CHECK(Probe::running(graph));
    panel.showInfoBanner("Closing");
    REQUIRE(pumpUntil([&] { return banner.get_opacity() > 0; }));
    panel.hideEngineCrashBanner();
    REQUIRE(pumpUntil([&] { return !Probe::running(panel); }));
    CHECK_FALSE(banner.get_visible());
    graph.setData({0.5, 0.8}, {}, 1, WinGraphMode::BothSide);
    REQUIRE(Probe::running(graph));
    panel.set_visible(false);
    CHECK_FALSE(Probe::running(graph));
}

TEST_CASE("UIR-02: unmap and destruction release frame and settings callbacks")
{
    if (!gtk_init_check()) return;
    Animations animations;
    Gtk::Window window;
    Gtk::Label label("Test");
    window.set_child(label);
    window.present();
    int snaps = 0;
    for (int i = 0; i < 5; ++i) {
        animations.set(true);
        REQUIRE(pumpUntil([&] { return label.get_mapped(); }));
        {
            motion::Clock clock(label, [](double) { return true; }, [&] { ++snaps; });
            clock.update(true);
            REQUIRE(clock.running());
            label.set_visible(false);
            CHECK_FALSE(clock.running());
            label.set_visible(true);
            REQUIRE(pumpUntil([&] { return label.get_mapped(); }));
            clock.update(true);
            REQUIRE(clock.running());
        }
        animations.set(false);
        CHECK(snaps == i + 1);
    }
}

TEST_CASE("UIR-02: optional UI preferences round-trip and tolerate invalid storage")
{
    const auto path = std::filesystem::temp_directory_path()
                      / ("ranls-" + std::to_string(g_get_monotonic_time()) + ".ui");
    CHECK_FALSE(ui_preferences::reducedMotion(path));
    std::ofstream(path) << "invalid";
    CHECK_FALSE(ui_preferences::reducedMotion(path));
    REQUIRE(ui_preferences::saveReducedMotion(path, true));
    CHECK(ui_preferences::reducedMotion(path));
    REQUIRE(ui_preferences::saveReducedMotion(path, false));
    CHECK_FALSE(ui_preferences::reducedMotion(path));
    CHECK_FALSE(ui_preferences::saveReducedMotion(path / "nested", true));
    std::filesystem::remove(path);
}

TEST_CASE("UIR-02: View menu toggle persists across window recreation without changing GTK")
{
    if (!gtk_init_check()) return;
    Animations animations;
    animations.set(true);
    const auto path = SettingsStorage::settingsFilePath().parent_path() / "rapfi-gui.ui";
    REQUIRE_FALSE(std::filesystem::exists(path));
    struct Cleanup {
        std::filesystem::path file;
        ~Cleanup() { std::filesystem::remove(file); }
    } cleanup{path};
    for (bool initial : {false, true}) {
        MainWindow window;
        auto action = window.lookup_action("reduce-motion");
        REQUIRE(action);
        bool state = !initial;
        action->get_state(state);
        CHECK(state == initial);
        action->activate();
        action->get_state(state);
        CHECK(state == !initial);
        CHECK(ui_preferences::reducedMotion(path) == !initial);
        CHECK(animations.settings->property_gtk_enable_animations().get_value());
    }
}
