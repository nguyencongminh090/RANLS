#include "vendor/doctest.h"
#include "main_window.h"

struct RanlsUir04Probe {
    static void exercise(MainWindow &window)
    {
        auto &strip = window.analysisPanel_.engineStatus();
        auto config = window.gameState_.engineConfig();
        config.enginePath.clear();
        window.gameState_.setEngineConfig(config);
        CHECK_FALSE(window.btnStop_->get_sensitive());
        window.coordinator_.setEnginePlays(EnginePlaysSide::Black);
        CHECK(window.btnStop_->get_sensitive());
        window.onStopAnalysis();
        CHECK_FALSE(window.btnStop_->get_sensitive());
        strip.signal_start.emit();
        bool settings = false;
        for (auto *dialog : Gtk::Window::list_toplevels()) {
            if (dialog->get_transient_for() != &window) continue;
            settings = true;
            dialog->hide();
        }
        CHECK(settings);
        CHECK_FALSE(strip.disconnected());
        config.enginePath = "no-such-folder/uir04-missing-engine";
        window.gameState_.setEngineConfig(config);
        strip.signal_start.emit();
        CHECK(strip.disconnected());
        CHECK(window.btnStart_->get_sensitive());
        CHECK_FALSE(window.btnStop_->get_sensitive());
        window.onStartAnalysis();
        CHECK(strip.disconnected());

        using State = EngineController::EngineState;
        auto reaches = [&](State expected) {
            auto deadline = g_get_monotonic_time() + 3000000;
            while (window.controller_.engineState() != expected &&
                   g_get_monotonic_time() < deadline) {
                g_main_context_iteration(nullptr, FALSE);
                g_usleep(1000);
            }
            return window.controller_.engineState() == expected;
        };
        config.enginePath = MOCK_ENGINE_PATH;
        window.gameState_.setEngineConfig(config);
        strip.signal_start.emit();
        CHECK_FALSE(strip.disconnected());
        REQUIRE(reaches(State::Idle));
        window.onStartAnalysis();
        REQUIRE(reaches(State::Analyzing));
        CHECK_FALSE(window.btnStart_->get_sensitive());
        CHECK(window.btnStop_->get_sensitive());
        window.onStopAnalysis();
        CHECK(strip.paused());
        CHECK(window.btnStart_->get_sensitive());
        REQUIRE(window.gameState_.makeMove({7,7}));
        CHECK_FALSE(strip.paused());
        strip.signal_stop.emit();
        REQUIRE(reaches(State::NotStarted));
        CHECK_FALSE(strip.disconnected());
        config.enginePath = MOCK_ENGINE_QUIT_PATH;
        window.gameState_.setEngineConfig(config);
        strip.signal_start.emit();
        REQUIRE(reaches(State::Crashed));
        CHECK_FALSE(strip.disconnected());
        CHECK(window.btnStart_->get_sensitive());
    }
};

TEST_CASE("UIR-04: armed Stop, missing path and failed launch with retry")
{
    if (!gtk_init_check()) return;
    MainWindow window;
    RanlsUir04Probe::exercise(window);
}
