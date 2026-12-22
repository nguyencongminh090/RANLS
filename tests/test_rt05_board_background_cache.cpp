// RT-05 regression: UI-26 repainted the wood, its shadow and the grid on every
// frame (diagonal gradient, six shadow fills), which made onDraw 2.5x slower and
// cost refreshes during live analysis. The static background is painted once per
// layout and copied afterwards. Rendered into image surfaces, no display.

#include "vendor/doctest.h"

#include "model/board_view_model.h"
#include "model/game_state.h"
#include "ui/board_renderer.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace {

enum class Target { Image, Recording };

std::vector<unsigned char> render(BoardRenderer &r, int size, int scale = 1, int extraHeight = 0,
                                  Target target = Target::Image)
{
    const int height = size + extraHeight;
    auto surf = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32,
                                            size * scale, height * scale);
    surf->set_device_scale(scale);
    r.setScaleFactor(scale);
    auto cr = Cairo::Context::create(surf);
    if (target == Target::Recording) {
        auto recording = Cairo::RecordingSurface::create();
        r.draw(Cairo::Context::create(recording), size, height);
        cr->set_source(recording, 0, 0);
        cr->paint();
    } else r.draw(cr, size, height);
    surf->flush();
    return {surf->get_data(), surf->get_data() + surf->get_stride() * height * scale};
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

namespace {

void addTags(BoardViewModel &vm, double alpha)
{
    vm.searchOverlay.clear();
    for (int i = 0; i < 10; ++i) {
        BoardViewModel::SearchOverlayMark m;
        // Corners and neighbours: text and rings reach the edge of their cell.
        m.pos     = {i < 5 ? 0 : 14, i % 5};
        m.winrate = 0.62 - 0.04 * i;
        m.label   = i % 2 ? "100%" : "-M123";
        m.isBest  = i == 0;
        m.alpha   = alpha;
        vm.searchOverlay.push_back(m);
    }
}

} // namespace

TEST_CASE("rt05: heat glows are painted once per strength and layout")
{
    GameState gs{15};
    BoardViewModel vm{gs};
    vm.update();
    addTags(vm, 1.0);
    BoardRenderer reused(vm);

    const auto first = render(reused, 640);
    const int painted = reused.glowRenders();
    CHECK(painted > 0);
    CHECK(painted <= 9);
    addTags(vm, 0.5);
    render(reused, 640);
    addTags(vm, 1.0);
    CHECK(render(reused, 640) == first);
    CHECK(reused.glowRenders() == painted);

    // A new size or scale never reuses a stale glow.
    BoardRenderer small(vm), sharp(vm);
    CHECK(render(reused, 500) == render(small, 500));
    CHECK(render(reused, 500, 2) == render(sharp, 500, 2));
}

TEST_CASE("rt05: the group bounds of a fading mark never crop it")
{
    GameState gs{15};
    BoardViewModel vm{gs};
    vm.update();
    BoardRenderer r(vm);
    for (int size : {320, 640, 900}) {
        addTags(vm, 1.0);
        const auto solid = render(r, size);
        addTags(vm, 0.9999);   // takes the fading path, looks solid
        const auto fading = render(r, size);
        int worst = 0;
        for (std::size_t i = 0; i < solid.size(); ++i)
            worst = std::max(worst, std::abs(int(solid[i]) - int(fading[i])));
        CAPTURE(size);
        // Compositing text through a group shifts edge pixels by up to 28 even
        // with no clip at all; a cropped glyph or ring differs by over 200.
        CHECK(worst <= 40);
    }
}

TEST_CASE("rt05: motion reuses search outlines and changing one label repaints just its outline")
{
    GameState gs{15};
    BoardViewModel vm{gs};
    vm.update();
    for (int i = 0; i < 20; ++i) {
        BoardViewModel::SearchOverlayMark mark;
        mark.pos = {i % 10, i / 10};
        mark.label = std::to_string(25 + i) + "%";
        vm.searchOverlay.push_back(mark);
    }
    BoardRenderer reused(vm);
    const auto first = render(reused, 640);
    vm.hoverMove = {7, 7};
    render(reused, 640);
    vm.hoverMove = {};
    CHECK(render(reused, 640) == first);
    CHECK(reused.tagOutlinePaints() == 20);

    vm.searchOverlay[1].label = "-M123";
    const auto updated = render(reused, 640);
    CHECK(updated != first);
    CHECK(reused.tagOutlinePaints() == 21);
    BoardRenderer fresh(vm);
    CHECK(updated == render(fresh, 640));
}

TEST_CASE("rt05: search labels follow the cell origin, font, size and scale")
{
    GameState gs{15};
    BoardViewModel vm{gs};
    vm.update();
    addTags(vm, 1.0);
    BoardRenderer reused(vm);
    render(reused, 640);
    BoardRenderer shifted(vm);
    CHECK(render(reused, 640, 1, 1) == render(shifted, 640, 1, 1));
    BoardRenderer small(vm), sharp(vm), serif(vm);
    CHECK(render(reused, 320) == render(small, 320));
    CHECK(render(reused, 320, 2) == render(sharp, 320, 2));
    // Like GTK, measure on a recording surface and replay at device scale.
    // At the same board size direct image drawing can use a different font.
    BoardRenderer recorded(vm);
    const auto replay = render(recorded, 320, 2, 0, Target::Recording);
    CHECK(render(reused, 320, 2, 0, Target::Recording) == replay);
    const int painted = reused.tagOutlinePaints();
    CHECK(render(reused, 320, 2, 0, Target::Recording) == replay);
    CHECK(reused.tagOutlinePaints() == painted);
    CHECK(render(reused, 320, 2) == render(sharp, 320, 2));
    reused.setLabelFontFamily("serif");
    serif.setLabelFontFamily("serif");
    CHECK(render(reused, 320, 2) == render(serif, 320, 2));
}

TEST_CASE("rt05: PV preview stones are shaded once per layout, not per stone per frame")
{
    GameState gs{15};
    gs.makeMove({7, 7});
    BoardViewModel vm{gs};
    vm.update();
    for (int i = 0; i < 12; ++i) vm.pvPreview.push_back({i, 2 + i % 3});
    BoardRenderer reused(vm);

    const auto first = render(reused, 640);
    const int painted = reused.stoneBodyPaints();
    for (int i = 0; i < 5; ++i) render(reused, 640);
    CHECK(reused.stoneBodyPaints() == painted);
    CHECK(render(reused, 640) == first);

    // The preview is really drawn, in both colours, and gone when it ends.
    const auto shown = vm.pvPreview;
    vm.pvPreview.clear();
    CHECK(render(reused, 640) != first);
    vm.pvPreview = {shown[0]};
    const auto black = render(reused, 640);
    vm.hoverStone = vm.hoverStone == Stone::Black ? Stone::White : Stone::Black;
    CHECK(render(reused, 640) != black);
    vm.pvPreview = shown;

    // A new size or scale never reuses a stale stone.
    BoardRenderer small(vm), sharp(vm);
    CHECK(render(reused, 500) == render(small, 500));
    CHECK(render(reused, 500, 2) == render(sharp, 500, 2));
}
