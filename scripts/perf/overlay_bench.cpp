// RT-05: time BoardRenderer::draw by overlay size and fade state, no display.
// "gtk" records into a recording surface and replays it onto an image, which is
// what Gtk::DrawingArea does; "image" draws straight onto an image surface.
// Build: overlay_bench.sh <output>. Optional argument: directory for PNG dumps.
#include "model/board_view_model.h"
#include "model/game_state.h"
#include "ui/board_renderer.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

// Tooltips are the only translated text in the model; the bench never shows one.
namespace i18n { std::string tr(std::string_view key) { return std::string(key); } }

using Mark = BoardViewModel::SearchOverlayMark;
constexpr int W = 640, H = 708;

static Cairo::RefPtr<Cairo::ImageSurface> image()
{
    return Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32, W, H);
}

static void frame(BoardRenderer &r, const Cairo::RefPtr<Cairo::ImageSurface> &out, bool gtk)
{
    auto cr = Cairo::Context::create(out);
    if (gtk) {
        auto rec = Cairo::RecordingSurface::create(Cairo::Rectangle{0, 0, W, H});
        r.draw(Cairo::Context::create(rec), W, H);
        cr->set_source(rec, 0, 0);
        cr->paint();
    } else {
        r.draw(cr, W, H);
    }
    out->flush();
}

int main(int argc, char **argv)
{
    std::printf("%-6s %6s %5s %5s  %6s %6s\n", "path", "stones", "marks", "alpha", "med", "p95");
    for (int stones : {7, 80})
        for (int marks : {0, 4, 20})
            for (double alpha : {1.0, 0.5}) {
                if (!marks && alpha < 1) continue;
                GameState gs{15};
                for (int i = 0; i < stones; ++i) gs.makeMove({i * 7 % 15, 5 + i / 15});
                BoardViewModel vm{gs};
                vm.update();
                for (int i = 0; i < marks; ++i) {
                    Mark m;
                    m.pos = {1 + i % 10, 1 + i / 10};
                    m.winrate = 0.62 - 0.02 * i;
                    m.label = std::to_string(62 - 2 * i) + "%";
                    m.isBest = i == 0;
                    m.alpha = alpha;
                    vm.searchOverlay.push_back(m);
                }
                BoardRenderer r(vm);
                for (bool gtk : {false, true}) {
                    auto out = image();
                    for (int i = 0; i < 20; ++i) frame(r, out, gtk);
                    std::vector<double> ms;
                    for (int i = 0; i < 300; ++i) {
                        const auto t = std::chrono::steady_clock::now();
                        frame(r, out, gtk);
                        ms.push_back(std::chrono::duration<double, std::milli>(
                                         std::chrono::steady_clock::now() - t).count());
                    }
                    std::sort(ms.begin(), ms.end());
                    std::printf("%-6s %6d %5d %5.1f  %6.2f %6.2f\n", gtk ? "gtk" : "image", stones,
                                marks, alpha, ms[150], ms[285]);
                    if (argc > 1) {
                        auto clean = image();
                        frame(r, clean, gtk);
                        clean->write_to_png(std::string(argv[1]) + "/" + (gtk ? "gtk" : "image") + "-"
                                            + std::to_string(stones) + "-" + std::to_string(marks)
                                            + (alpha < 1 ? "-fade.png" : ".png"));
                    }
                }
            }
}
