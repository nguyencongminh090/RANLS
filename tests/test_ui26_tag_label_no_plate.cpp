// UI-26 regression: UIR-04 painted every engine tag label on an opaque dark
// rectangle, which hid the board and the heat glow. Labels must be bare text
// (light glyphs with a thin dark outline) again, and show the evaluation only:
// the PV rank belongs to the PV list and the tooltip.
//
// Rendered into a Cairo image surface, no display. A plate is a solid block of
// near-black pixels; a glyph outline covers only a small part of the cell.

#include "vendor/doctest.h"

#include "model/board_view_model.h"
#include "model/game_state.h"
#include "ui/board_renderer.h"

#include <cstdint>
#include <string>

namespace {

struct Ink {
    double dark  = 0;   ///< near-black share of the cell
    double light = 0;   ///< near-white share of the cell
};

Ink inkAt(int size, const std::string &label, double winrate, bool ranked)
{
    GameState gs{15};
    BoardViewModel vm{gs};
    vm.update();
    const Coord c{6, 6};   // not a star point
    BoardViewModel::SearchOverlayMark best, tag;
    best.pos = Coord{1, 1};
    best.label = "90%";
    best.winrate = 0.9;
    best.isBest = true;
    tag.pos = c;
    tag.label = label;
    tag.winrate = winrate;
    vm.searchOverlay = {best, tag};

    BoardRenderer r(vm);
    if (ranked) {
        PVLine line;
        line.pvIndex = 2;
        line.moves = {c};
        r.setCandidates({line});
    }
    auto surf = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32, size, size);
    r.draw(Cairo::Context::create(surf), size, size);
    surf->flush();

    const auto g = r.computeGeometry(size, size);
    const int x0 = static_cast<int>(g.marginLeft + g.cellSize * c.x);
    const int y0 = static_cast<int>(g.marginTop + g.cellSize * c.y);
    const int n = static_cast<int>(g.cellSize);
    Ink ink;
    for (int y = y0; y < y0 + n; ++y) {
        const auto *row = reinterpret_cast<const uint32_t *>(surf->get_data() + y * surf->get_stride());
        for (int x = x0; x < x0 + n; ++x) {
            const uint32_t p = row[x];
            const int lum = (((p >> 16) & 0xFF) + ((p >> 8) & 0xFF) + (p & 0xFF)) / 3;
            if (lum < 60) ink.dark += 1;
            if (lum > 225) ink.light += 1;
        }
    }
    ink.dark /= double(n) * n;
    ink.light /= double(n) * n;
    return ink;
}

}  // namespace

TEST_CASE("UI-26: engine tag labels have no dark background plate")
{
    for (int size : {1000, 640}) {
        for (bool ranked : {false, true}) {
            for (double winrate : {0.88, 0.2}) {   // strong glow / weak glow on bare wood
                for (const char *label : {"44%", "50.5%", "-M12"}) {
                    CAPTURE(size);
                    CAPTURE(ranked);
                    CAPTURE(winrate);
                    CAPTURE(label);
                    const Ink ink = inkAt(size, label, winrate, ranked);
                    MESSAGE("dark " << ink.dark << " light " << ink.light);
                    CHECK(ink.dark < 0.12);
                    CHECK(ink.light > 0.02);   // the text itself is still there
                    // A ranked candidate draws exactly like an unranked one.
                    const Ink plain = inkAt(size, label, winrate, false);
                    CHECK(ink.dark == plain.dark);
                    CHECK(ink.light == plain.light);
                }
            }
        }
    }
}
