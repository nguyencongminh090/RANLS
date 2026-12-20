// RT-05 regression: UI-26 repainted the wood, its shadow and the grid on every
// frame (diagonal gradient, six shadow fills), which made onDraw 2.5x slower and
// cost refreshes during live analysis. The static background is painted once per
// layout and copied afterwards. Rendered into image surfaces, no display.

#include "vendor/doctest.h"

#include "model/board_view_model.h"
#include "model/game_state.h"
#include "ui/board_renderer.h"

#include <cstring>
#include <vector>

namespace {

std::vector<unsigned char> render(BoardRenderer &r, int size, int scale = 1)
{
    auto surf = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32,
                                            size * scale, size * scale);
    surf->set_device_scale(scale);
    r.setScaleFactor(scale);
    r.draw(Cairo::Context::create(surf), size, size);
    surf->flush();
    return {surf->get_data(), surf->get_data() + surf->get_stride() * size * scale};
}

} // namespace

TEST_CASE("rt05: the board background is painted once per layout, not per frame")
{
    GameState gs{15};
    BoardViewModel vm{gs};
    vm.update();
    BoardRenderer r(vm);

    const auto first = render(r, 640);
    for (int i = 0; i < 5; ++i) {
        vm.hoverMove = {i, i};
        render(r, 640);
    }
    CHECK(r.backgroundRenders() == 1);

    vm.hoverMove = {};
    CHECK(render(r, 640) == first);
}

TEST_CASE("rt05: a new size, board size or scale never reuses a stale background")
{
    GameState gs{15};
    BoardViewModel vm{gs};
    vm.update();
    BoardRenderer reused(vm);
    render(reused, 640);

    auto fresh = [&](int size, int scale) {
        BoardRenderer r(vm);
        return render(r, size, scale);
    };
    CHECK(render(reused, 500) == fresh(500, 1));
    CHECK(render(reused, 500, 2) == fresh(500, 2));
    gs.newGame(19);
    vm.update();
    CHECK(render(reused, 500, 2) == fresh(500, 2));
    CHECK(reused.backgroundRenders() == 4);
}
