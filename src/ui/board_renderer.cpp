#include "board_renderer.h"
#include "board_geometry.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>

// ── Board colors ─────────────────────────────────────────────────────────────
static constexpr double kBoardR = 0.87, kBoardG = 0.72, kBoardB = 0.53; // Wood
static constexpr double kGridR  = 0.26, kGridG  = 0.18, kGridB  = 0.10; // Warm ink on wood
// UX-06: the coordinate labels are drawn in the margin *outside* the wood
// board (on the widget background), so their colour is not a fixed constant
// any more -- BoardView feeds BoardRenderer the themed foreground colour via
// setCoordinateColor() each frame (see BoardRenderer::coordR_/G_/B_). The
// earlier UX-03 fix assumed the labels sat on the wood; they never did.
static constexpr double kLastR  = 0.85, kLastG  = 0.20, kLastB  = 0.20;
// UX-08: hover crosshair + emphasised margin labels.
static constexpr double kCrossR = 0.10, kCrossG = 0.25, kCrossB = 0.55, kCrossAlpha = 0.45;
static constexpr double kHoverAlpha   = 0.50;
static constexpr double kGhostAlpha   = 0.65;
static constexpr double kVariantR     = 0.78, kVariantG   = 0.45, kVariantB   = 0.04;
// UX-07: below this cell size (px) corner badges and branch counts are hidden
// (22x22 boards have small cells; the badges would just be noise).
static constexpr double kMinBadgeCell = 20.0;
static constexpr double kDatabaseR    = 0.40, kDatabaseG  = 0.75, kDatabaseB  = 0.40;

static void set_source_from_winrate(const Cairo::RefPtr<Cairo::Context>& cr, double winrate, double alpha) {
    // HSV color from winrate: hue = (100-wr)*1.8 → 0°=green, 180°=red.
    double wrPct = std::clamp(winrate, 0.0, 1.0) * 100.0;
    double hue   = (100.0 - wrPct) * 1.8;  // degrees
    double sat   = 0.75;
    double val   = 0.85;

    // HSV → RGB conversion.
    double c = val * sat;
    double x2 = c * (1.0 - std::fabs(std::fmod(hue / 60.0, 2.0) - 1.0));
    double m2 = val - c;
    double rr, gg, bb;
    if      (hue < 60)  { rr = c;  gg = x2; bb = 0; }
    else if (hue < 120) { rr = x2; gg = c;  bb = 0; }
    else if (hue < 180) { rr = 0;  gg = c;  bb = x2; }
    else if (hue < 240) { rr = 0;  gg = x2; bb = c; }
    else if (hue < 300) { rr = x2; gg = 0;  bb = c; }
    else                { rr = c;  gg = 0;  bb = x2; }
    rr += m2; gg += m2; bb += m2;

    cr->set_source_rgba(rr, gg, bb, alpha);
}

// ═════════════════════════════════════════════════════════════════════════════
BoardRenderer::BoardRenderer(const BoardViewModel &viewModel)
    : vm_(viewModel)
{
}

BoardRenderer::Geometry BoardRenderer::computeGeometry(int width, int height) const
{
    Geometry g;
    int bs = vm_.boardSize;
    if (bs <= 0) return g;

    double usableW = width  - 2.0 * kCoordMargin;
    double usableH = height - 2.0 * kCoordMargin;
    g.cellSize   = std::min(usableW, usableH) / bs;
    g.boardPx    = static_cast<int>(g.cellSize * bs);
    g.marginLeft = (width  - g.boardPx) / 2.0;
    g.marginTop  = (height - g.boardPx) / 2.0;
    return g;
}

// ── Shared painters ─────────────────────────────────────────────────────────
// UI-26: every text on the wood goes through here: bold, centred on its ink
// box, shrunk to maxWidth. Light text on wood or glow passes an outline alpha:
// a thin soft contour that follows the glyphs, never a filled plate.
void BoardRenderer::drawText(const Cairo::RefPtr<Cairo::Context> &cr, const std::string &text,
                             double cx, double cy, double size, double maxWidth,
                             const Ink &ink, double outline, TagOutline *tag)
{
    cr->select_font_face(labelFamily_, Cairo::ToyFontFace::Slant::NORMAL,
                         Cairo::ToyFontFace::Weight::BOLD);
    cr->set_font_size(size);
    Cairo::TextExtents ext;
    cr->get_text_extents(text, ext);
    if (ext.width > maxWidth && ext.width > 0.0) {
        size = std::max(6.0, size * maxWidth / ext.width);
        cr->set_font_size(size);
        cr->get_text_extents(text, ext);
    }
    // x/y_bearing: offset of the ink box from the origin (see UI-20).
    const double tx = cx - ext.width / 2.0 - ext.x_bearing;
    const double ty = cy - ext.height / 2.0 - ext.y_bearing;

    if (outline > 0.0) {
        cr->save();
        cr->begin_new_path();
        cr->set_source_rgba(0.10, 0.07, 0.04, outline);
        auto font = cr->get_scaled_font();
        if (!tag || !tag->mask || tag->text != text || tag->font->cobj() != font->cobj() ||
            tag->antialias != cr->get_antialias()) {
            cr->move_to(tx, ty + size * 0.04);   // a touch lower: reads as a shadow
            cr->text_path(text);
            cr->set_line_join(Cairo::Context::LineJoin::ROUND);
            cr->set_line_width(std::max(1.5, size * 0.17));
            if (tag) {
                cacheTagOutline(cr, *tag);
                tag->text = text;
                tag->font = font;
            } else cr->stroke();
        }
        if (tag) cr->mask(tag->mask, tag->x, tag->y);
        cr->restore();
    }
    cr->set_source_rgba(ink.r, ink.g, ink.b, ink.a);
    cr->move_to(tx, ty);
    cr->show_text(text);
    cr->begin_new_path();   // show_text leaves a current point
}

// RT-05: the contour stroke dominates board drawing at twenty tags. Copy the
// original glyph path so the mask agrees with the target's font metrics even
// when GTK records at 1× for replay at 2×. The text itself stays on the target.
void BoardRenderer::cacheTagOutline(const Cairo::RefPtr<Cairo::Context> &cr, TagOutline &tag)
{
    ++tagOutlinePaints_;
    double left, top, right, bottom;
    cr->get_path_extents(left, top, right, bottom);
    // Round joins extend half the stroke past the path. Include one more
    // logical pixel for antialiasing, keeping the origin on a whole pixel.
    const double pad = 0.5 * cr->get_line_width() + 1;
    tag.x = std::floor(left - pad);
    tag.y = std::floor(top - pad);
    const int w = static_cast<int>(std::ceil(right + pad) - tag.x);
    const int h = static_cast<int>(std::ceil(bottom + pad) - tag.y);
    tag.mask = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::A8, w * scale_, h * scale_);
    tag.mask->set_device_scale(scale_);
    auto paint = Cairo::Context::create(tag.mask);
    paint->translate(-tag.x, -tag.y);
    tag.antialias = cr->get_antialias();
    paint->set_antialias(tag.antialias);
    paint->set_line_join(cr->get_line_join());
    paint->set_line_width(cr->get_line_width());
    const std::unique_ptr<Cairo::Path> path(cr->copy_path());
    paint->append_path(*path);
    paint->stroke();
    cr->begin_new_path();
}

// One stone body for real, ghost and hover stones: lit from the top left.
void BoardRenderer::drawStoneBody(const Cairo::RefPtr<Cairo::Context> &cr, Stone stone,
                                  double cx, double cy, double alpha)
{
    ++stoneBodyPaints_;
    const double r = stoneRadius();
    const bool black = stone == Stone::Black;
    auto g = Cairo::RadialGradient::create(cx - r * 0.35, cy - r * 0.40, r * 0.05,
                                           cx - r * 0.15, cy - r * 0.15, r * 1.20);
    if (black) {
        g->add_color_stop_rgba(0.0, 0.36, 0.36, 0.38, alpha);
        g->add_color_stop_rgba(0.5, 0.15, 0.15, 0.16, alpha);
        g->add_color_stop_rgba(1.0, 0.05, 0.05, 0.06, alpha);
    } else {
        g->add_color_stop_rgba(0.0, 1.00, 1.00, 1.00, alpha);
        g->add_color_stop_rgba(0.6, 0.95, 0.95, 0.94, alpha);
        g->add_color_stop_rgba(1.0, 0.78, 0.77, 0.75, alpha);
    }
    cr->begin_new_path();
    cr->arc(cx, cy, r, 0, 2 * std::numbers::pi);
    cr->set_source(g);
    cr->fill_preserve();
    if (black) cr->set_source_rgba(0.0, 0.0, 0.0, 0.6 * alpha);
    else       cr->set_source_rgba(0.42, 0.38, 0.33, 0.60 * alpha);
    cr->set_line_width(1.0);
    cr->stroke();
}

void BoardRenderer::updateStoneSprites()
{
    if (blackSprite_ && spriteCell_ == cellSize_ && spriteScale_ == scale_) return;
    spriteCell_  = cellSize_;
    spriteScale_ = scale_;
    spriteHalf_  = static_cast<int>(std::ceil(cellSize_ * 0.56)) + 1;
    const int side = 2 * spriteHalf_ + 1;
    const double c = spriteHalf_ + 0.5;
    for (Stone stone : {Stone::Black, Stone::White}) {
        auto surf = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32,
                                                side * scale_, side * scale_);
        surf->set_device_scale(scale_);
        auto cr = Cairo::Context::create(surf);
        // Soft contact shadow, down and to the right of the light.
        const double sx = c + cellSize_ * 0.02, sy = c + cellSize_ * 0.04;
        auto g = Cairo::RadialGradient::create(sx, sy, stoneRadius() * 0.90,
                                               sx, sy, stoneRadius() * 1.13);
        g->add_color_stop_rgba(0.0, 0.12, 0.06, 0.0, 0.45);
        g->add_color_stop_rgba(1.0, 0.12, 0.06, 0.0, 0.0);
        cr->set_source(g);
        cr->paint();
        drawStoneBody(cr, stone, c, c, 1.0);
        (stone == Stone::Black ? blackSprite_ : whiteSprite_) = surf;

        // RT-05: the translucent stone of the PV preview, without a shadow.
        auto ghost = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32,
                                                 side * scale_, side * scale_);
        ghost->set_device_scale(scale_);
        drawStoneBody(Cairo::Context::create(ghost), stone, c, c, kGhostAlpha);
        (stone == Stone::Black ? blackGhost_ : whiteGhost_) = ghost;
    }
}

// ── Coordinate helpers ──────────────────────────────────────────────────────
double BoardRenderer::cellCenterX(int x) const
{
    return marginLeft_ + cellSize_ * (x + 0.5);
}

double BoardRenderer::cellCenterY(int y) const
{
    return marginTop_ + cellSize_ * (y + 0.5);
}

double BoardRenderer::stoneRadius() const
{
    return cellSize_ * 0.44;
}

// ═════════════════════════════════════════════════════════════════════════════
void BoardRenderer::draw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height)
{
    int bs = vm_.boardSize;
    if (bs <= 0) return;

    // Compute cell size to fit the available area (leaving coord margins).
    Geometry geo = computeGeometry(width, height);
    cellSize_   = geo.cellSize;
    boardPx_    = geo.boardPx;
    marginLeft_ = geo.marginLeft;
    marginTop_  = geo.marginTop;

    // ── Layer pipeline ──────────────────────────────────────────────────────
    // UI-17: every layer runs inside its own save()/restore() so font face,
    // font size, line width and source colour set by one layer (e.g. the BOLD
    // "X" of drawForbiddenPoints) can never leak into the next one.
    // The base face is the one the text layers used to inherit from the
    // coordinate labels (sans-serif, normal), now set once so it survives restore().
    cr->select_font_face("sans-serif", Cairo::ToyFontFace::Slant::NORMAL,
                         Cairo::ToyFontFace::Weight::NORMAL);
    auto layer = [&](void (BoardRenderer::*draw)(const Cairo::RefPtr<Cairo::Context> &)) {
        cr->save();
        // save()/restore() does NOT cover the current path: a text layer
        // (show_text) leaves a current point, and the next layer's first
        // arc() would then draw a stray connecting line from it.
        cr->begin_new_path();
        (this->*draw)(cr);
        cr->restore();
    };
    layer(&BoardRenderer::drawGrid);
    layer(&BoardRenderer::drawCrosshair);
    layer(&BoardRenderer::drawSearchGlow);
    layer(&BoardRenderer::drawStones);
    layer(&BoardRenderer::drawLastMove);
    // UX-07 order: variant -> database -> engine overlay (incl. best ring) ->
    // lost/forbidden -> PV ghost -> hover, so the lower-priority marks stay
    // visible under (or beside) the engine's.
    layer(&BoardRenderer::drawVariantMarkers);
    layer(&BoardRenderer::drawDatabaseMarkers);
    layer(&BoardRenderer::drawSearchOverlay);
    layer(&BoardRenderer::drawForbiddenPoints);
    layer(&BoardRenderer::drawPVHighlight);
    layer(&BoardRenderer::drawHover);
}

// ── 1. GridLayer ─────────────────────────────────────────────────────────────
void BoardRenderer::drawGrid(const Cairo::RefPtr<Cairo::Context> &cr)
{
    int bs = vm_.boardSize;

    // RT-05: painting the gradient and shadow live costs a few ms per frame, so
    // copy a cached image. The origin is a whole pixel: same rasterisation.
    constexpr int kPad = 16;   // room for the drop shadow around the board
    const double ox = std::floor(marginLeft_) - kPad, oy = std::floor(marginTop_) - kPad;
    const int side = boardPx_ + 2 * kPad + 1;
    const BackgroundKey key{cellSize_, marginLeft_, marginTop_, boardPx_, bs, scale_};
    if (!background_ || key != backgroundKey_) {
        tagOutlines_.clear();   // glyph positions also depend on this layout and scale
        background_ = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32,
                                                  side * scale_, side * scale_);
        background_->set_device_scale(scale_);
        auto cache = Cairo::Context::create(background_);
        cache->translate(-ox, -oy);
        paintBackground(cache);
        backgroundKey_ = key;
        ++backgroundRenders_;
    }
    cr->set_source(background_, ox, oy);
    cr->rectangle(ox, oy, side, side);
    cr->fill();

    paintCoordinates(cr);
}

void BoardRenderer::paintBackground(const Cairo::RefPtr<Cairo::Context> &cr)
{
    int bs = vm_.boardSize;

    // Board background (wood color).
    // UI-22: soft drop shadow, rounded wood panel with a subtle vertical
    // gradient and a thin darker border. Purely cosmetic; geometry unchanged.
    const double radius = std::min(8.0, cellSize_ * 0.25);
    auto roundRect = [&](double x, double y, double w, double h) {
        cr->begin_new_path();
        cr->arc(x + w - radius, y + radius,     radius, -std::numbers::pi / 2, 0);
        cr->arc(x + w - radius, y + h - radius, radius, 0, std::numbers::pi / 2);
        cr->arc(x + radius,     y + h - radius, radius, std::numbers::pi / 2, std::numbers::pi);
        cr->arc(x + radius,     y + radius,     radius, std::numbers::pi, 3 * std::numbers::pi / 2);
        cr->close_path();
    };
    const double bx = marginLeft_, by = marginTop_, bpx = boardPx_;
    for (int i = 6; i >= 1; --i) {
        roundRect(bx - i + 1, by - i + 4, bpx + 2 * i - 2, bpx + 2 * i - 2);
        cr->set_source_rgba(0, 0, 0, 0.045);
        cr->fill();
    }
    roundRect(bx, by, bpx, bpx);
    auto grad = Cairo::LinearGradient::create(bx, by, bx + bpx * 0.35, by + bpx);
    grad->add_color_stop_rgb(0.0, kBoardR + 0.03, kBoardG + 0.04, kBoardB + 0.04);
    grad->add_color_stop_rgb(1.0, kBoardR - 0.03, kBoardG - 0.03, kBoardB - 0.04);
    cr->set_source(grad);
    cr->fill_preserve();
    cr->set_source_rgba(0.35, 0.22, 0.08, 0.70);
    cr->set_line_width(1.0);
    cr->stroke();
    // Bevel: a light inner edge.
    roundRect(bx + 1.0, by + 1.0, bpx - 2.0, bpx - 2.0);
    cr->set_source_rgba(1.0, 0.94, 0.80, 0.45);
    cr->stroke();

    // Grid lines, snapped to pixel centres so every 1px line is equally crisp.
    auto snap = [](double v) { return std::floor(v) + 0.5; };
    const double gx0 = snap(cellCenterX(0)), gx1 = snap(cellCenterX(bs - 1));
    const double gy0 = snap(cellCenterY(0)), gy1 = snap(cellCenterY(bs - 1));
    cr->set_source_rgba(kGridR, kGridG, kGridB, 0.80);
    cr->set_line_width(1.0);
    for (int i = 1; i < bs - 1; ++i) {
        const double x = snap(cellCenterX(i)), y = snap(cellCenterY(i));
        cr->move_to(x, gy0);
        cr->line_to(x, gy1);
        cr->move_to(gx0, y);
        cr->line_to(gx1, y);
    }
    cr->stroke();
    // The outer frame is heavier, as on a real board.
    cr->set_source_rgb(kGridR, kGridG, kGridB);
    cr->set_line_width(cellSize_ >= kMinBadgeCell ? 2.0 : 1.0);
    cr->rectangle(gx0, gy0, gx1 - gx0, gy1 - gy0);
    cr->stroke();

    // Star points (tengen, corners, and edge midpoints), generalized from the
    // traditional 15×15 layout: offset-3-from-edge points plus the true
    // center. PROTO-02: this used to be hardcoded to `bs == 15`, so every
    // other board size silently lost its star points. Only odd sizes have a
    // single-intersection center, and sizes below 9 have no room for corner
    // and center star points to stay distinct -- both are cleanly omitted
    // rather than drawing something misleading.
    if (bs % 2 == 1 && bs >= 9) {
        double dotR = std::max(1.8, cellSize_ * 0.075);
        int offset = 3;
        int center = bs / 2;
        int far    = bs - 1 - offset;
        int stars[][2] = {
            {offset, offset}, {offset, far}, {far, offset}, {far, far},
            {center, center},
            {offset, center}, {far, center}, {center, offset}, {center, far},
        };
        cr->set_source_rgb(kGridR, kGridG, kGridB);
        for (auto &s : stars) {
            cr->arc(cellCenterX(s[0]), cellCenterY(s[1]), dotR, 0, 2 * std::numbers::pi);
            cr->fill();
        }
    }
}

void BoardRenderer::paintCoordinates(const Cairo::RefPtr<Cairo::Context> &cr)
{
    const int bs = vm_.boardSize;

    // Coordinate labels.
    if (vm_.viewConfig.showCoordinates) {
        // UX-04 (confirmed defect): with only a floor and no ceiling, this
        // scaled unboundedly with cellSize_ -- on a 5x5 board (large cells)
        // it grew past the fixed kCoordMargin reserve and the labels were
        // visibly clipped by the menu bar / left edge of the drawing area.
        // Cap it so the label always fits the fixed-size margin regardless
        // of board size.
        cr->set_font_size(std::clamp(cellSize_ * 0.35, 9.0, 16.0));

        // UX-08: the hovered cell's column letter / row number are emphasised
        // (bold + accent colour). Only for a valid empty cell, like the crosshair.
        const Coord hov = vm_.hoverMove;
        const bool hot  = hov.isValid(bs) && !vm_.isOccupied(hov);
        auto setLabelStyle = [&](bool emphasised) {
            if (emphasised) {
                cr->set_source_rgb(hotR_, hotG_, hotB_);
                cr->select_font_face(labelFamily_, Cairo::ToyFontFace::Slant::NORMAL,
                                     Cairo::ToyFontFace::Weight::BOLD);
            } else {
                cr->set_source_rgba(coordR_, coordG_, coordB_, 0.78);
                cr->select_font_face(labelFamily_, Cairo::ToyFontFace::Slant::NORMAL,
                                     Cairo::ToyFontFace::Weight::NORMAL);
            }
        };

        Cairo::TextExtents ext;
        for (int i = 0; i < bs; ++i) {
            // Column labels (A-O) at top.
            char col = 'A' + i;
            std::string label(1, col);
            setLabelStyle(hot && hov.x == i);
            cr->get_text_extents(label, ext);
            cr->move_to(cellCenterX(i) - ext.width / 2.0 - ext.x_bearing, marginTop_ - kLabelGap);
            cr->show_text(label);

            // Row labels (15..1 top to bottom) at left.
            std::string row = std::to_string(bs - i);
            setLabelStyle(hot && hov.y == i);
            cr->get_text_extents(row, ext);
            cr->move_to(marginLeft_ - ext.x_advance - kLabelGap, cellCenterY(i) + ext.height / 2.0);
            cr->show_text(row);
        }
    }
}

// ── 1b. CrosshairLayer (UX-08) ───────────────────────────────────────────────
void BoardRenderer::drawCrosshair(const Cairo::RefPtr<Cairo::Context> &cr)
{
    const Coord h = vm_.hoverMove;
    if (!h.isValid(vm_.boardSize)) return;
    // Occupied cells follow the UI-16 rule (no hover feedback on a real stone):
    // no crosshair there either.
    if (vm_.isOccupied(h)) return;

    const double x0 = cellCenterX(0), x1 = cellCenterX(vm_.boardSize - 1);
    const double y0 = cellCenterY(0), y1 = cellCenterY(vm_.boardSize - 1);
    cr->set_source_rgba(kCrossR, kCrossG, kCrossB, kCrossAlpha);
    cr->set_line_width(std::max(2.0, cellSize_ * 0.05));
    cr->move_to(x0, cellCenterY(h.y));
    cr->line_to(x1, cellCenterY(h.y));
    cr->move_to(cellCenterX(h.x), y0);
    cr->line_to(cellCenterX(h.x), y1);
    cr->stroke();
}

// ── 2. StoneLayer ────────────────────────────────────────────────────────────
void BoardRenderer::drawStones(const Cairo::RefPtr<Cairo::Context> &cr)
{
    const double r = stoneRadius();

    // Shadow and body come from a cached sprite: gradients painted live cost
    // about 25 ms per frame on a full board, and the board redraws on every
    // tick of an eased overlay.
    updateStoneSprites();
    for (auto &[pos, stone] : vm_.stones) {
        const double cx = cellCenterX(pos.x), cy = cellCenterY(pos.y);
        // Whole-pixel origin (crisp blit), centred on the snapped grid lines.
        const double ox = std::floor(cx) - spriteHalf_, oy = std::floor(cy) - spriteHalf_;
        cr->set_source(stone == Stone::Black ? blackSprite_ : whiteSprite_, ox, oy);
        cr->rectangle(ox, oy, 2 * spriteHalf_ + 1, 2 * spriteHalf_ + 1);
        cr->fill();
        if (!vm_.viewConfig.showMoveNumbers) continue;
        // UX-07: O(1) lookup from the view model's per-update index map.
        const int moveIndex = vm_.moveNumberAt(pos);
        if (moveIndex <= 0) continue;

        // With move numbers on, the last move is a red number instead of a dot.
        const bool black = stone == Stone::Black;
        Ink ink = black ? Ink{0.94, 0.94, 0.94} : Ink{0.10, 0.10, 0.10};
        if (pos == vm_.lastMove) ink = black ? Ink{1.00, 0.42, 0.36} : Ink{0.80, 0.10, 0.10};
        // UX-04: maxWidth keeps 3-digit numbers inside the stone on small cells.
        drawText(cr, std::to_string(moveIndex), cx, cy, std::max(8.0, cellSize_ * 0.45),
                 2.0 * r * 0.80, ink);
    }
}

// ── 3. LastMoveLayer ─────────────────────────────────────────────────────────
void BoardRenderer::drawLastMove(const Cairo::RefPtr<Cairo::Context> &cr)
{
    if (!vm_.lastMove.isValid(vm_.boardSize))
        return;
    const double cx = cellCenterX(vm_.lastMove.x);
    const double cy = cellCenterY(vm_.lastMove.y);
    if (!best_.isValid(vm_.boardSize) && emphasis_ > 0) {
        cr->set_source_rgba(kLastR, kLastG, kLastB, emphasis_ * 0.7);
        cr->set_line_width(2.0);
        cr->arc(cx, cy, stoneRadius() * 1.08, 0, 2 * std::numbers::pi);
        cr->stroke();
    }
    if (vm_.viewConfig.showMoveNumbers) {
        // Last move is already highlighted as red move number.
        return;
    }

    cr->set_source_rgb(kLastR, kLastG, kLastB);
    cr->arc(cx, cy, std::max(2.0, stoneRadius() * 0.26), 0, 2 * std::numbers::pi);
    cr->fill();
}

// ── 3b. ForbiddenPointLayer (UI-03) ──────────────────────────────────────────
// UI-03: indication only -- these points remain fully clickable (see
// GameState::makeMove, which never consults RenjuRule). UI-26: the plain red
// cross of Renju diagrams. The shape carries the meaning without colour
// (UX-03) and stays distinct from the engine's "lost" mark, a ringed cross.
void BoardRenderer::drawForbiddenPoints(const Cairo::RefPtr<Cairo::Context> &cr)
{
    const double d = cellSize_ * 0.19;
    cr->set_line_cap(Cairo::Context::LineCap::ROUND);
    for (const auto &pos : vm_.forbiddenPoints) {
        if (!pos.isValid(vm_.boardSize)) continue;
        const double cx = cellCenterX(pos.x), cy = cellCenterY(pos.y);
        cr->begin_new_path();
        cr->move_to(cx - d, cy - d);
        cr->line_to(cx + d, cy + d);
        cr->move_to(cx - d, cy + d);
        cr->line_to(cx + d, cy - d);
        cr->set_source_rgba(0.78, 0.10, 0.08, 0.95);
        cr->set_line_width(std::max(1.8, cellSize_ * 0.075));
        cr->stroke();
    }
}

// ── 4. DatabaseMarkerLayer ───────────────────────────────────────────────────
// UX-07: database entries are OUTLINED (stroke-only) diamonds so they read as
// "book knowledge" next to the engine's filled discs. The best entry gets a
// thicker outline. On a cell that also carries an engine mark the diamond
// shrinks to a corner badge (no label); below kMinBadgeCell the badge is
// dropped entirely (the engine mark wins).
bool BoardRenderer::hasEngineMark(Coord c) const
{
    for (const auto &m : vm_.searchOverlay)
        if (m.pos == c) return true;
    return false;
}

void BoardRenderer::drawDatabaseMarkers(const Cairo::RefPtr<Cairo::Context> &cr)
{
    if (vm_.databaseMarkers.empty()) return;

    const double r = stoneRadius() * 0.55;

    for (const auto &m : vm_.databaseMarkers) {
        if (!m.pos.isValid(vm_.boardSize)) continue;
        double cx = cellCenterX(m.pos.x);
        double cy = cellCenterY(m.pos.y);

        // A previous marker's show_text leaves a current point; without this
        // the next path would start with a stray line from the old label.
        cr->begin_new_path();
        const bool badge = hasEngineMark(m.pos);
        if (badge && cellSize_ < kMinBadgeCell) continue;

        double dr = r;
        if (badge) {
            dr = cellSize_ * 0.14;
            cx += cellSize_ * 0.30;
            cy -= cellSize_ * 0.30;
        }

        // Heat-coloured outline (HSV ramp unchanged).
        if (m.eval >= 0) {
            set_source_from_winrate(cr, m.eval, 0.95);
        } else {
            cr->set_source_rgba(kDatabaseR, kDatabaseG, kDatabaseB, 0.95);
        }
        const double thin  = std::max(1.5, cellSize_ * 0.05);
        const double thick = std::max(2.5, cellSize_ * 0.08);
        cr->set_line_width(m.isBest ? thick : thin);
        cr->move_to(cx, cy - dr);
        cr->line_to(cx + dr, cy);
        cr->line_to(cx, cy + dr);
        cr->line_to(cx - dr, cy);
        cr->close_path();
        cr->stroke();

        // Label text (eval text only; no bound/comment glyphs). Not on badges.
        // Below kMinBadgeCell they would be illegible; the tooltip has them.
        if (!badge && !m.label.empty() && cellSize_ >= kMinBadgeCell)
            drawText(cr, m.label, cx, cy, std::max(8.0, cellSize_ * 0.28), cellSize_ * 0.92,
                     {1.0, 1.0, 1.0}, 0.75);
    }
}

// ── 5. VariantMarkerLayer ────────────────────────────────────────────────────
// UX-07: ring + centre dot (the dot alone was easy to lose under other
// marks). The ring is larger than the engine tag disc / best ring so it stays
// visible around them. With > 1 branches a count badge sits at the bottom-right
// corner (hidden below kMinBadgeCell).
void BoardRenderer::drawVariantMarkers(const Cairo::RefPtr<Cairo::Context> &cr)
{
    if (vm_.variantMarkers.empty()) return;

    const double rRing = stoneRadius() * 0.80;
    const double rDot  = stoneRadius() * 0.22;

    for (const auto &m : vm_.variantMarkers) {
        if (!m.pos.isValid(vm_.boardSize)) continue;
        double cx = cellCenterX(m.pos.x);
        double cy = cellCenterY(m.pos.y);

        cr->begin_new_path();   // see drawDatabaseMarkers
        cr->set_source_rgba(kVariantR, kVariantG, kVariantB, 0.9);
        cr->set_line_width(std::max(1.5, cellSize_ * 0.06));
        cr->arc(cx, cy, rRing, 0, 2 * std::numbers::pi);
        cr->stroke();
        cr->arc(cx, cy, rDot, 0, 2 * std::numbers::pi);
        cr->fill();

        if (m.branchCount > 1 && cellSize_ >= kMinBadgeCell) {
            const double bx = cx + cellSize_ * 0.30;
            const double by = cy + cellSize_ * 0.30;
            const double br = cellSize_ * 0.17;
            cr->set_source_rgba(kVariantR, kVariantG, kVariantB, 1.0);
            cr->arc(bx, by, br, 0, 2 * std::numbers::pi);
            cr->fill();

            drawText(cr, std::to_string(m.branchCount), bx, by, std::max(7.0, cellSize_ * 0.24),
                     br * 1.7, {1.0, 1.0, 1.0});
        }
    }
}

// ── 6. SearchOverlayLayer (PROTO-06 — live per-cell search feedback) ─────────
// One mark per empty cell, already resolved single-winner by
// BoardViewModel::update() (priority tag > lost > best > examined > examining).
// The winrate tag keeps the HSV heat colour (hue red→cyan by win%, like the
// reference winrate2colorstr); the other marks use fixed, shape-distinct
// glyphs so they read without relying on colour alone.
std::string BoardRenderer::rankDetail(Coord c) const
{
    auto it = ranks_.find(c);
    if (it != ranks_.end())
        for (const auto &mark : vm_.searchOverlay)
            if (mark.pos == c && mark.kind == BoardViewModel::SearchOverlayMark::Kind::Tag)
                return analysis_display::rankLabel(it->second, true);
    return {};
}

// UI-26: the heat glow is its own layer under the stones, so it lies on the
// wood and never tints a neighbouring stone.
void BoardRenderer::drawSearchGlow(const Cairo::RefPtr<Cairo::Context> &cr)
{
    const auto &marks = animatedOverlay_ ? *animatedOverlay_ : vm_.searchOverlay;
    if (marks.empty()) return;
    using Kind = BoardViewModel::SearchOverlayMark::Kind;

    // Sabaki heatmap (Shudan `.shudan-heat_N`): each analysed move is a soft,
    // blurred blob -- not a hard disc -- whose colour/size/opacity come from a
    // strength 1..9 (red < purple < blue < green; 9 = best, widest glow).
    // Sabaki derives strength from visits*winrate relative to the best move;
    // we have no visits here, so it is the winrate gap to the best tag.
    struct Heat { double r, g, b, spread, blur, alpha; };
    static const Heat kHeat[9] = {
        {0.941, 0.137, 0.067, 0.40, 0.75, 0.7},   // 1 #F02311
        {0.941, 0.137, 0.067, 0.40, 0.75, 0.8},   // 2
        {0.573, 0.153, 0.561, 0.45, 0.80, 0.7},   // 3 #92278F
        {0.573, 0.153, 0.561, 0.50, 0.85, 0.8},   // 4
        {0.282, 0.525, 0.835, 0.55, 0.90, 0.7},   // 5 #4886D5
        {0.282, 0.525, 0.835, 0.60, 1.00, 0.8},   // 6
        {0.282, 0.525, 0.835, 0.75, 1.00, 0.8},   // 7
        {0.349, 0.659, 0.059, 0.90, 1.00, 0.7},   // 8 #59A80F
        {0.349, 0.659, 0.059, 1.00, 1.00, 0.8},   // 9
    };
    double bestWinrate = 0.0;
    for (const auto &m : marks)
        if (m.kind == Kind::Tag && m.alpha > 0.0) bestWinrate = std::max(bestWinrate, m.winrate);
    // Steeper than Sabaki's ratio: one strength step per 4 winrate points below
    // the best tag (7 pts -> blue, 20 pts -> purple, 32+ pts -> red).
    constexpr double kPointsPerStep = 0.04;
    auto strengthOf = [&](const BoardViewModel::SearchOverlayMark &m) {
        if (m.isBest) return 9;
        const int steps = static_cast<int>(std::lround((bestWinrate - m.winrate) / kPointsPerStep));
        return std::clamp(9 - steps, 1, 9);
    };
    // Sabaki's blobs reach ~2 cells across; gomoku tags sit on adjacent cells,
    // so the whole glow is scaled down to stay readable.
    constexpr double kGlowScale = 0.6;
    // RT-05: one cached image per strength; a gradient per tag per frame was the
    // dearest part of the overlay. rOut peaks at 0.9 of a cell (strength 9).
    if (glowCell_ != cellSize_ || glowScale_ != scale_) {
        glowSprites_ = {};
        glowCell_  = cellSize_;
        glowScale_ = scale_;
        glowHalf_  = static_cast<int>(std::ceil(cellSize_ * 0.9)) + 1;
    }
    const int side = 2 * glowHalf_ + 1;
    auto glowSprite = [&](int strength) -> const Cairo::RefPtr<Cairo::ImageSurface> & {
        auto &sprite = glowSprites_[strength - 1];
        if (sprite) return sprite;
        const Heat &h = kHeat[strength - 1];
        // box-shadow `0 0 blur spread`: solid out to spread - blur/2, gone at spread + blur/2.
        const double rIn  = std::max(0.0, h.spread - h.blur / 2.0) * kGlowScale * cellSize_;
        const double rOut = (h.spread + h.blur / 2.0) * kGlowScale * cellSize_;
        const double c = glowHalf_ + 0.5;
        auto g = Cairo::RadialGradient::create(c, c, rIn, c, c, rOut);
        g->add_color_stop_rgba(0.0, h.r, h.g, h.b, h.alpha);
        g->add_color_stop_rgba(1.0, h.r, h.g, h.b, 0.0);
        sprite = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32,
                                             side * scale_, side * scale_);
        sprite->set_device_scale(scale_);
        auto paint = Cairo::Context::create(sprite);
        paint->set_source(g);
        paint->arc(c, c, rOut, 0, 2 * std::numbers::pi);
        paint->fill();
        ++glowRenders_;
        return sprite;
    };
    auto drawHeat = [&](double gx, double gy, int strength, double alpha) {
        // Whole-pixel origin, like the stone sprites.
        const double ox = std::floor(gx) - glowHalf_, oy = std::floor(gy) - glowHalf_;
        cr->set_source(glowSprite(strength), ox, oy);
        cr->rectangle(ox, oy, side, side);
        if (alpha >= 1.0) {
            cr->fill();
            return;
        }
        cr->save();
        cr->clip();
        cr->paint_with_alpha(alpha);
        cr->restore();
    };

    for (const auto &m : marks) {
        if (!m.pos.isValid(vm_.boardSize) || m.alpha <= 0.0) continue;
        // UI-18: a best move that carries a non-Tag mark (lost/examined/
        // examining) still glows; Kind::Best is its own cyan disc.
        if (m.kind == Kind::Tag || (m.isBest && m.kind != Kind::Best))
            drawHeat(cellCenterX(m.pos.x), cellCenterY(m.pos.y), strengthOf(m), m.alpha);
    }
}

void BoardRenderer::drawSearchOverlay(const Cairo::RefPtr<Cairo::Context> &cr)
{
    // PROTO-09: the eased copy when BoardView animates, else the model's own.
    const auto &marks = animatedOverlay_ ? *animatedOverlay_ : vm_.searchOverlay;
    if (marks.empty()) return;
    // Paint only at the live target, independently of the tag's own fade.
    if (emphasis_ > 0 && best_.isValid(vm_.boardSize) && !vm_.isOccupied(best_)) {
        cr->begin_new_path();
        cr->set_source_rgba(hotR_, hotG_, hotB_, emphasis_);
        cr->set_line_width(2.0);
        cr->arc(cellCenterX(best_.x), cellCenterY(best_.y),
                stoneRadius() * (0.95 + 0.18 * emphasis_), 0, 2 * std::numbers::pi);
        cr->stroke();
    }

    using Kind = BoardViewModel::SearchOverlayMark::Kind;
    const double rMark = stoneRadius() * 0.42;
    for (const auto &m : marks) {
        if (!m.pos.isValid(vm_.boardSize)) continue;
        if (m.alpha <= 0.0) continue;
        cr->begin_new_path();   // see drawDatabaseMarkers (tag text -> next arc)
        double cx = cellCenterX(m.pos.x);
        double cy = cellCenterY(m.pos.y);
        // PROTO-09: a mark that is fading in/out is drawn into a group and
        // composited once, so its glyph and text fade as one.
        const bool fading = m.alpha < 1.0;
        if (fading) {
            // RT-05: a group is as large as the clip, so bound it to the mark
            // instead of the whole board. Whole pixels keep the edge invisible.
            const double half = std::ceil(cellSize_ * 0.6) + 4.0;
            cr->save();
            cr->rectangle(std::floor(cx) - half, std::floor(cy) - half, 2 * half + 1, 2 * half + 1);
            cr->clip();
            cr->push_group();
        }

        switch (m.kind) {
        case Kind::Tag: {
            if (m.isBest) {
                cr->set_source_rgba(0.13, 0.33, 0.04, 0.95);
                cr->set_line_width(std::max(1.5, cellSize_ * 0.045));
                cr->arc(cx, cy, cellSize_ * 0.46, 0, 2 * std::numbers::pi);
                cr->stroke();
            }
            // "100.0%" carries no more than "100%" but costs two glyphs.
            std::string value = m.label;
            if (value.ends_with(".0%")) value.replace(value.size() - 3, 3, "%");
            // The PV rank is left to the PV list and the cell tooltip.
            drawText(cr, value, cx, cy, std::max(8.0, cellSize_ * 0.34), cellSize_ * 0.94,
                     {1.0, 1.0, 1.0}, 0.70, &tagOutlines_[m.pos]);
            break;
        }
        case Kind::Lost: {
            // Losing root move — red ring + diagonal cross.
            cr->set_source_rgba(0.80, 0.12, 0.12, 0.85);
            cr->set_line_width(std::max(1.5, cellSize_ * 0.05));
            cr->arc(cx, cy, rMark, 0, 2 * std::numbers::pi);
            cr->stroke();
            double d = rMark * 0.72;
            cr->move_to(cx - d, cy - d);
            cr->line_to(cx + d, cy + d);
            cr->move_to(cx - d, cy + d);
            cr->line_to(cx + d, cy - d);
            cr->stroke();
            break;
        }
        case Kind::Best: {
            // Current best root move — filled cyan disc + ring.
            cr->set_source_rgba(0.15, 0.75, 0.85, 0.45);
            cr->arc(cx, cy, rMark, 0, 2 * std::numbers::pi);
            cr->fill();
            cr->set_source_rgba(0.10, 0.55, 0.70, 0.95);
            cr->set_line_width(std::max(1.5, cellSize_ * 0.05));
            cr->arc(cx, cy, rMark, 0, 2 * std::numbers::pi);
            cr->stroke();
            break;
        }
        case Kind::Examined: {
            cr->set_source_rgba(0.30, 0.24, 0.18, 0.45);
            cr->arc(cx, cy, rMark * 0.5, 0, 2 * std::numbers::pi);
            cr->fill();
            break;
        }
        case Kind::Examining: {
            cr->set_source_rgba(1.0, 0.88, 0.25, 0.90);
            cr->arc(cx, cy, rMark * 0.6, 0, 2 * std::numbers::pi);
            cr->fill_preserve();
            cr->set_source_rgba(0.45, 0.32, 0.02, 0.85);
            cr->set_line_width(std::max(1.0, cellSize_ * 0.025));
            cr->stroke();
            break;
        }
        }

        if (fading) {
            cr->pop_group_to_source();
            cr->paint_with_alpha(m.alpha);
            cr->restore();
        }
    }
}

// ── 7. PVHighlightLayer (ghost stones) ───────────────────────────────────────
void BoardRenderer::drawPVHighlight(const Cairo::RefPtr<Cairo::Context> &cr)
{
    if (vm_.pvPreview.empty()) return;

    updateStoneSprites();
    Stone  side  = vm_.hoverStone;  // Side to move determines first ghost color.

    for (size_t i = 0; i < vm_.pvPreview.size(); ++i) {
        const auto &pos = vm_.pvPreview[i];
        if (!pos.isValid(vm_.boardSize)) continue;
        if (vm_.isOccupied(pos)) continue;   // UI-16: never paint a ghost over a real stone

        double cx = cellCenterX(pos.x);
        double cy = cellCenterY(pos.y);

        // Alternate colors: first move = side to move, then alternating.
        Stone ghostColor = (i % 2 == 0) ? side
                           : (side == Stone::Black ? Stone::White : Stone::Black);

        // RT-05: shading each ghost live cost about 0.07 ms per stone per frame.
        const double ox = std::floor(cx) - spriteHalf_, oy = std::floor(cy) - spriteHalf_;
        cr->set_source(ghostColor == Stone::Black ? blackGhost_ : whiteGhost_, ox, oy);
        cr->rectangle(ox, oy, 2 * spriteHalf_ + 1, 2 * spriteHalf_ + 1);
        cr->fill();
        drawText(cr, std::to_string(i + 1), cx, cy, std::max(8.0, cellSize_ * 0.36),
                 stoneRadius() * 1.5,
                 ghostColor == Stone::Black ? Ink{1.0, 1.0, 1.0} : Ink{0.10, 0.10, 0.10});
    }
}

// ── 8. HoverLayer ────────────────────────────────────────────────────────────
void BoardRenderer::drawHover(const Cairo::RefPtr<Cairo::Context> &cr)
{
    if (!vm_.hoverMove.isValid(vm_.boardSize)) return;
    if (vm_.isOccupied(vm_.hoverMove)) return;   // UI-16: no hover stone over a real stone

    drawStoneBody(cr, vm_.hoverStone == Stone::Black ? Stone::Black : Stone::White,
                  cellCenterX(vm_.hoverMove.x), cellCenterY(vm_.hoverMove.y), kHoverAlpha);
}
