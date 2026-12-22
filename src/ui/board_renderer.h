#pragma once

#include "analysis_display.h"
#include <array>
#include <map>
#include <string>
#include <vector>

#include "model/board_view_model.h"

#include <cairomm/cairomm.h>

/// Renders the Gomoku board using layered Cairo drawing.
/// Reads only from BoardViewModel — never touches GameState directly.
class BoardRenderer {
public:
    explicit BoardRenderer(const BoardViewModel &viewModel);

    void setCandidates(const std::vector<PVLine> &lines) { ranks_ = analysis_display::ranks(lines); }
    std::string rankDetail(Coord c) const;

    /// Draw the full board into the given Cairo context.
    /// @param cr      Cairo context.
    /// @param width   Available pixel width.
    /// @param height  Available pixel height.
    void draw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height);

    /// Layout geometry for a given widget size and the view model's current
    /// board size: cell size, board-area margins, and board pixel extent.
    struct Geometry {
        double cellSize   = 0.0;
        double marginLeft = 0.0;
        double marginTop  = 0.0;
        int    boardPx    = 0;
    };

    /// Compute the board layout geometry for (width, height). UX-04: this is
    /// the single source of truth for board geometry -- draw() and
    /// BoardView::pixelToCoord() both call this instead of each keeping an
    /// independent copy of the cell-size/margin formula (previously these
    /// diverged silently since board_view.cpp:6 duplicated
    /// board_renderer.cpp's kCoordMargin constant and formula).
    Geometry computeGeometry(int width, int height) const;

    /// UX-06: the coordinate labels (A–O / 1–N) are drawn in the margin
    /// *outside* the wood board, i.e. on the widget/app background — not on
    /// the wood. A fixed dark-brown (tuned for wood by UX-03) is invisible
    /// there under a dark theme. BoardView passes its themed foreground
    /// colour (get_color()) here each frame so the labels track the theme
    /// and stay legible in both light and dark.
    void setCoordinateColor(double r, double g, double b)
    {
        coordR_ = r;
        coordG_ = g;
        coordB_ = b;
    }

    void setCoordinateAccent(double r, double g, double b)
    {
        hotR_ = r;
        hotG_ = g;
        hotB_ = b;
    }

    /// UI-23: font family for the coordinate labels. BoardView passes the
    /// widget's own (desktop UI) family so the margin labels match the rest
    /// of the interface instead of fontconfig's generic "sans-serif".
    void setLabelFontFamily(std::string family)
    {
        if (!family.empty()) labelFamily_ = std::move(family);
    }

    /// PROTO-09: draw this eased copy of the search overlay (owned by the
    /// caller's SearchOverlayAnimator) instead of vm_.searchOverlay. nullptr
    /// (the default) draws the view model's overlay as is.
    void setAnimatedSearchOverlay(const std::vector<BoardViewModel::SearchOverlayMark> *marks)
    {
        animatedOverlay_ = marks;
    }

    /// Device pixels per logical pixel, so cached images stay sharp on HiDPI.
    void setScaleFactor(int scale) { scale_ = scale > 0 ? scale : 1; }

    /// RT-05: how many times the static background has been painted.
    int backgroundRenders() const { return backgroundRenders_; }
    /// RT-05: how many heat-glow images have been painted.
    int glowRenders() const { return glowRenders_; }
    /// RT-05: how many stone bodies have been shaded live, gradient and all.
    int stoneBodyPaints() const { return stoneBodyPaints_; }
    /// RT-05: how many search label outlines have been rasterised.
    int tagOutlinePaints() const { return tagOutlinePaints_; }

    void setEmphasis(Coord best, double strength)
    {
        best_ = best;
        emphasis_ = strength;
    }

private:
    analysis_display::Ranks ranks_;
    Coord best_;
    double emphasis_ = 0;

    // ── Layer methods (called in order) ─────────────────────────────────────
    void drawGrid(const Cairo::RefPtr<Cairo::Context> &cr);
    /// RT-05: shadow, wood, grid lines and star points. Nothing here may depend
    /// on per-frame state: drawGrid() caches the result.
    void paintBackground(const Cairo::RefPtr<Cairo::Context> &cr);
    void paintCoordinates(const Cairo::RefPtr<Cairo::Context> &cr);
    /// Everything paintBackground() reads; a change repaints the cache.
    struct BackgroundKey {
        double cellSize = 0, marginLeft = 0, marginTop = 0;
        int boardPx = 0, boardSize = 0, scale = 0;
        bool operator==(const BackgroundKey &) const = default;
    };
    Cairo::RefPtr<Cairo::ImageSurface> background_;
    BackgroundKey backgroundKey_;
    int backgroundRenders_ = 0;
    /// UX-08: faint row/column line through the hovered EMPTY cell, drawn
    /// above the grid and below stones/marks so nothing is hidden.
    void drawCrosshair(const Cairo::RefPtr<Cairo::Context> &cr);
    void drawStones(const Cairo::RefPtr<Cairo::Context> &cr);
    void drawLastMove(const Cairo::RefPtr<Cairo::Context> &cr);
    void drawDatabaseMarkers(const Cairo::RefPtr<Cairo::Context> &cr);
    void drawVariantMarkers(const Cairo::RefPtr<Cairo::Context> &cr);
    /// PROTO-06: one single-winner-per-cell live search overlay layer
    /// (replaces the old drawCandidateMoves). Walks vm_.searchOverlay, already
    /// resolved by BoardViewModel to one mark per cell.
    void drawSearchGlow(const Cairo::RefPtr<Cairo::Context> &cr);
    void drawSearchOverlay(const Cairo::RefPtr<Cairo::Context> &cr);
    void drawPVHighlight(const Cairo::RefPtr<Cairo::Context> &cr);
    void drawHover(const Cairo::RefPtr<Cairo::Context> &cr);
    /// UI-03: draws vm_.forbiddenPoints (already computed by the model --
    /// RenjuRule, src/model/renju_rule.h). Indication only: a marked point is
    /// still fully clickable/playable, this layer never blocks input.
    void drawForbiddenPoints(const Cairo::RefPtr<Cairo::Context> &cr);

    /// UX-07: true if the engine overlay carries a mark on `c` (database mark
    /// then shrinks to a corner badge). Linear scan; no allocation.
    bool hasEngineMark(Coord c) const;

    // ── Shared painters (UI-26) ─────────────────────────────────────────────
    struct Ink { double r, g, b, a = 1.0; };
    /// One alpha mask per board cell. The scaled font identifies the family,
    /// size, hinting and transform used on the original target surface.
    struct TagOutline {
        std::string text;
        Cairo::RefPtr<Cairo::ScaledFont> font;
        Cairo::Antialias antialias{};
        double x = 0, y = 0;
        Cairo::RefPtr<Cairo::ImageSurface> mask;
    };
    std::map<Coord, TagOutline> tagOutlines_;
    int tagOutlinePaints_ = 0;
    void cacheTagOutline(const Cairo::RefPtr<Cairo::Context> &cr, TagOutline &tag);

    /// Bold text centred on (cx, cy) by its ink box, shrunk to `maxWidth`.
    /// `outline` > 0 adds a thin dark contour of that alpha for light text on wood.
    void drawText(const Cairo::RefPtr<Cairo::Context> &cr, const std::string &text,
                  double cx, double cy, double size, double maxWidth,
                  const Ink &ink, double outline = 0.0, TagOutline *tag = nullptr);
    /// Shaded stone, painted live. Used for the cached images and the hover stone.
    void drawStoneBody(const Cairo::RefPtr<Cairo::Context> &cr, Stone stone,
                       double cx, double cy, double alpha);

    /// Re-render the cached stone images when the cell size or scale changed.
    void updateStoneSprites();
    Cairo::RefPtr<Cairo::ImageSurface> blackSprite_, whiteSprite_;
    Cairo::RefPtr<Cairo::ImageSurface> blackGhost_, whiteGhost_;   ///< PV preview stones
    double spriteCell_  = 0.0;
    int    spriteScale_ = 0;
    int    spriteHalf_  = 0;   ///< sprite side is 2 * half + 1 logical pixels
    int    scale_       = 1;
    int    stoneBodyPaints_ = 0;

    /// RT-05: heat-glow images by strength 1..9, painted on first use and
    /// dropped when the cell size or scale changes.
    std::array<Cairo::RefPtr<Cairo::ImageSurface>, 9> glowSprites_;
    double glowCell_    = 0.0;
    int    glowScale_   = 0;
    int    glowHalf_    = 0;   ///< sprite side is 2 * half + 1 logical pixels
    int    glowRenders_ = 0;

    // ── Coordinate helpers ──────────────────────────────────────────────────
    /// Convert board coordinate (x, y) to pixel center.
    double cellCenterX(int x) const;
    double cellCenterY(int y) const;

    /// Pixel radius for a stone.
    double stoneRadius() const;

    const BoardViewModel &vm_;

    // UX-06: coordinate-label colour, updated per-frame by BoardView from the
    // widget's themed foreground. Defaults to the old wood-tuned dark brown.
    double coordR_ = 0.20, coordG_ = 0.14, coordB_ = 0.08;
    double hotR_ = 0.15, hotG_ = 0.50, hotB_ = 0.90;
    std::string labelFamily_ = "sans-serif";

    // Computed during draw():
    double cellSize_   = 0.0;
    double marginLeft_ = 0.0;
    double marginTop_  = 0.0;
    int    boardPx_    = 0;

    const std::vector<BoardViewModel::SearchOverlayMark> *animatedOverlay_ = nullptr;
};
