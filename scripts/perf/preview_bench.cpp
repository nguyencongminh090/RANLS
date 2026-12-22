// RT-05: cost of the PV preview (drawPVHighlight). Each frame is recorded and replayed onto
// an image, as Gtk::DrawingArea does. No display. Build with overlay_bench.sh (BENCH=preview_bench).
#include "model/board_view_model.h"
#include "model/game_state.h"
#include "ui/board_renderer.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace i18n { std::string tr(std::string_view key) { return std::string(key); } }

int main(int argc, char **argv)   // optional argument: PNG prefix, one image per count
{
    GameState gs{15};
    for (auto p : std::vector<Coord>{{7, 7}, {8, 6}, {8, 8}, {6, 6}, {7, 6}, {6, 8}, {7, 9}}) gs.makeMove(p);
    BoardViewModel vm{gs};
    vm.update();
    BoardRenderer r(vm);
    r.setLabelFontFamily("Noto Sans");
    for (int ghosts : {0, 10, 20, 40}) {
        vm.pvPreview.clear();
        for (int i = 0; static_cast<int>(vm.pvPreview.size()) < ghosts; ++i) {
            const Coord c{i * 7 % 15, (i * 7 / 15 + i * 4) % 15};
            if (!vm.isOccupied(c) && std::find(vm.pvPreview.begin(), vm.pvPreview.end(), c) == vm.pvPreview.end())
                vm.pvPreview.push_back(c);
        }
        std::vector<double> ms;
        auto target = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 640, 708);
        for (int i = 0; i < 400; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            auto rec = Cairo::RecordingSurface::create(Cairo::Rectangle{0, 0, 640, 708});
            r.draw(Cairo::Context::create(rec), 640, 708);
            auto cr = Cairo::Context::create(target);
            cr->set_source(rec, 0, 0);
            cr->paint();
            target->flush();
            ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }
        if (argc > 1) {
            auto one = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 640, 708);
            r.draw(Cairo::Context::create(one), 640, 708);
            one->write_to_png(std::string(argv[1]) + std::to_string(ghosts) + ".png");
        }
        std::sort(ms.begin(), ms.end());
        std::printf("ghosts %2d  med %.2f  p95 %.2f ms\n", ghosts, ms[200], ms[380]);
    }
}
