// RT-05: time BoardView::onDraw on an image surface with a fixed search fixture.
// Build like frame_probe.cpp (PROBE_SRC=draw_bench.cpp). Argument: PV line count.
#include "application.h"
#include "main_window.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

struct RanlsUir02Probe {
    static void draw(BoardView &view, const Cairo::RefPtr<Cairo::Context> &cr)
    {
        view.onDraw(cr, 640, 708);
    }
};

static int lines = 4;

struct RanlsUir03Probe {
    MainWindow &w;

    void run()
    {
        auto &s = w.gameState_;
        for (auto p : std::vector<Coord>{{7, 7}, {8, 6}, {8, 8}, {6, 6}, {7, 6}, {6, 8}, {7, 9}}) s.makeMove(p);
        s.setAnalyzing(true);
        std::vector<PVLine> pvs;
        AnalysisOverlay overlay;
        for (int i = 0; i < lines; i++) {
            PVLine pv;
            pv.pvIndex = i + 1;
            pv.depth = 12;
            pv.score = 0.6 - 0.02 * i;
            for (int k = 0; k < 8; k++) pv.moves.push_back({2 + (i + k) % 11, 2 + (i / 11) * 2 + k % 3});
            overlay.cells[pv.moves.front()] = {"62%", 12, pv.score, 1, false};
            pvs.push_back(pv);
        }
        overlay.bestMove = pvs.front().moves.front();
        s.setAnalysisData(pvs, EngineStatus{});
        s.setAnalysisOverlay(overlay);
        s.flush();
        w.boardViewModel_.update();
        w.boardView_.queueRedraw();

        // Let the overlay animation settle before timing.
        Glib::signal_timeout().connect_once([this] {
            auto surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 640, 708);
            auto cr = Cairo::Context::create(surface);
            std::vector<gint64> us;
            for (int i = 0; i < 600; i++) {
                w.boardViewModel_.hoverMove = {i % 15, i / 15 % 15};
                const auto begin = g_get_monotonic_time();
                RanlsUir02Probe::draw(w.boardView_, cr);
                surface->flush();
                us.push_back(g_get_monotonic_time() - begin);
            }
            std::sort(us.begin(), us.end());
            if (const char *png = std::getenv("DUMP")) {
                auto one = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 640, 708);
                RanlsUir02Probe::draw(w.boardView_, Cairo::Context::create(one));
                one->write_to_png(png);
            }
            std::printf("lines %d overlay_cells %zu draw ms med %.2f p95 %.2f\n", lines,
                        w.boardViewModel_.searchOverlay.size(), us[300] / 1000.0, us[570] / 1000.0);
            std::fflush(stdout);
            std::_Exit(0);
        }, 800);
    }
};

int main(int argc, char **argv)
{
    if (argc > 1) lines = std::atoi(argv[1]);
    auto app = RapfiApplication::create();
    app->signal_activate().connect([&] {
        auto *w = dynamic_cast<MainWindow *>(app->get_active_window());
        if (!w) std::abort();
        w->set_default_size(1280, 800);
        Glib::signal_timeout().connect_once([w] { (new RanlsUir03Probe{*w})->run(); }, 500);
    });
    return app->run();
}
