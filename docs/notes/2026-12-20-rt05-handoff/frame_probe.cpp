// RT-05 live frame pacing probe (workload of the UIR-08 measurements).
// Build with scripts/perf/build_probe.sh. PROBE_FLAGS for old revisions:
//   -DPROBE_FRIEND=<friend of MainWindow in that revision> -DPROBE_SPLIT=<fixed split, px>
// Env: STRESS=1 adds the 96-move branch.
// Output (stdout, monotonic microseconds):
//   F counter update layout paint after_paint loop_gap pv_lines analyzing board_w board_h
//   P counter presentation predicted refresh_interval   (counter is 5 frames old)
//   E kind time        kind: pv = RT-01 delivery, overlay, log = text buffer change
#include "application.h"
#include "main_window.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

#ifndef PROBE_FRIEND
#define PROBE_FRIEND RanlsUir03Probe
#endif

namespace {
gint64 start, update, layout, paint, watch, gap;
int frame;

void event(const char *kind) { std::printf("E %s %ld\n", kind, g_get_monotonic_time()); }

// Every other GtkNative below the window: these share its frame clock.
void natives(GtkWidget *w, std::string &out)
{
    for (auto *c = gtk_widget_get_first_child(w); c; c = gtk_widget_get_next_sibling(c)) {
        if (GTK_IS_NATIVE(c) && gtk_widget_get_realized(c))
            out += std::string(" ") + G_OBJECT_TYPE_NAME(c) + (gtk_widget_get_mapped(c) ? ":mapped" : ":hidden");
        natives(c, out);
    }
}

void watchLogs(Gtk::Widget &widget)
{
    if (auto *text = dynamic_cast<Gtk::TextView *>(&widget))
        text->get_buffer()->signal_changed().connect([] { event("log"); });
    for (auto *c = widget.get_first_child(); c; c = c->get_next_sibling()) watchLogs(*c);
}
} // namespace

struct PROBE_FRIEND {
    MainWindow &w;

    void setup()
    {
        auto &s = w.gameState_;
        for (auto p : std::vector<Coord>{{7, 7}, {8, 6}, {8, 8}, {6, 6}, {7, 6}, {9, 7}}) s.makeMove(p);
        for (int i = 0; i < 3; i++) s.undoMove();
        s.makeMove({6, 8});
        s.makeMove({7, 9});
        if (std::getenv("STRESS")) {
            std::vector<int> cells;
            for (int i = 0; i < 225; i++) cells.push_back(i);
            std::shuffle(cells.begin(), cells.end(), std::mt19937(98));
            int count = 0;
            for (int i : cells)
                if (s.makeMove({i % 15, i / 15}) && ++count == 96) break;
            std::fprintf(stderr, "deep %d\n", count);
            while (count--) s.undoMove();
        }
        s.signal_engine_analysis.connect([] { event("pv"); });
        s.signal_analysis_overlay.connect([] { event("overlay"); });
        watchLogs(w);
        w.get_application()->inhibit(w, Gtk::Application::InhibitFlags::IDLE, "frame measurement");
        w.onStartAnalysis();

        const std::string mode = std::getenv("MODE") ? std::getenv("MODE") : "natural";
        if (mode != "natural") gtk_widget_set_can_target(gtk_window_get_child(GTK_WINDOW(w.gobj())), FALSE);
        if (mode == "shown" || mode == "hidden") {
            auto *pop = gtk_popover_new();
            gtk_popover_set_child(GTK_POPOVER(pop), gtk_label_new("probe"));
            gtk_popover_set_autohide(GTK_POPOVER(pop), FALSE);
            gtk_widget_set_parent(pop, GTK_WIDGET(w.boardView_.gobj()));
            gtk_popover_popup(GTK_POPOVER(pop));
            if (mode == "hidden")
                g_timeout_add(2000, +[](gpointer q) -> gboolean { gtk_popover_popdown(GTK_POPOVER(q)); return FALSE; }, pop);
        }
        Glib::signal_timeout().connect([this] {
            static std::string last = "-";
            std::string now; natives(GTK_WIDGET(w.gobj()), now);
            if (now != last) std::printf("N %ld%s\n", g_get_monotonic_time(), now.empty() ? " none" : now.c_str());
            last = now;
            return true;
        }, 100);

        w.add_tick_callback([this](auto const &) {
            update = g_get_monotonic_time();
            if (!start) start = update;
#ifdef PROBE_SPLIT
            if (w.mainHPaned_.get_position() != PROBE_SPLIT) w.mainHPaned_.set_position(PROBE_SPLIT);
#endif
            auto &vm = w.boardViewModel_;
            vm.hoverMove = {frame % 15, frame / 15 % 15};
            auto &pv = w.gameState_.pvLines();
            if (frame % 6 == 0)
                vm.pvPreview = frame % 12 && !pv.empty() ? pv.front().moves : std::vector<Coord>{};
            w.boardView_.queue_draw();
            if (frame % 60 == 0 && !w.gameState_.isAnalyzing()) w.onStartAnalysis();
            ++frame;
            if (update - start > (std::getenv("DUR") ? std::atoll(std::getenv("DUR")) : 35) * 1000000) {
                Glib::signal_idle().connect_once([this] { w.close(); });
                return false;
            }
            return true;
        });

        auto *clock = w.get_frame_clock()->gobj();
        g_signal_connect(clock, "layout", G_CALLBACK(+[](GdkFrameClock *, gpointer) { layout = g_get_monotonic_time(); }), nullptr);
        g_signal_connect(clock, "paint", G_CALLBACK(+[](GdkFrameClock *, gpointer) { paint = g_get_monotonic_time(); }), nullptr);
        g_signal_connect(clock, "after-paint", G_CALLBACK(+[](GdkFrameClock *c, gpointer data) {
            if (!update) return;
            auto &w = *static_cast<MainWindow *>(data);
            const auto counter = gdk_frame_clock_get_frame_counter(c);
            std::printf("F %ld %ld %ld %ld %ld %ld %zu %d %d %d\n", counter, update, layout, paint,
                        g_get_monotonic_time(), gap, w.gameState_.pvLines().size(),
                        int(w.gameState_.isAnalyzing()), w.boardView_.get_width(), w.boardView_.get_height());
            if (auto *t = gdk_frame_clock_get_timings(c, counter - 5))
                std::printf("P %ld %ld %ld %ld\n", counter - 5, gdk_frame_timings_get_presentation_time(t),
                            gdk_frame_timings_get_predicted_presentation_time(t),
                            gdk_frame_timings_get_refresh_interval(t));
            update = layout = paint = gap = 0;
        }), &w);

        auto surface = w.get_surface();
        auto monitor = w.get_display()->get_monitor_at_surface(surface);
        std::fprintf(stderr, "monitor %s scale %d renderer %s\n",
                     monitor ? monitor->get_connector().c_str() : "?", w.get_scale_factor(),
                     G_OBJECT_TYPE_NAME(gtk_native_get_renderer(GTK_NATIVE(w.gobj()))));

        watch = g_get_monotonic_time();
        Glib::signal_timeout().connect([] {
            auto n = g_get_monotonic_time();
            gap = std::max(gap, n - watch);
            watch = n;
            return true;
        }, 16);
    }
};

int main()
{
    auto app = RapfiApplication::create();
    app->signal_activate().connect([&] {
        auto *w = dynamic_cast<MainWindow *>(app->get_active_window());
        if (!w) std::abort();
        w->set_default_size(1280, 800);
        Glib::signal_timeout().connect_once([w] { (new PROBE_FRIEND{*w})->setup(); }, 500);
    });
    return app->run();
}
