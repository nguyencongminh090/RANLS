#include "board_view.h"
#include "theme.h"
#include "tree_labels.h"
#include "board_geometry.h"

#include <algorithm>
#include <cmath>

BoardView::BoardView(BoardViewModel &viewModel)
    : vm_(viewModel)
    , renderer_(viewModel)
    , clock_(*this, [this](double dt) {
        // Keep PROTO-09's stall cap for the tag animator only.
        const bool overlay = overlayAnim_.animating() && overlayAnim_.advance(std::min(dt, 0.1));
        const bool emphasis = emphasis_.advance(dt);
        queue_draw();
        return overlay || emphasis;
    }, [this] {
        overlayAnim_.snap();
        emphasis_.snap();
        queue_draw();
    })
{
    add_css_class("board");
    set_focusable(true);
    set_focus_on_click(false);
    property_accessible_role() = Gtk::Accessible::Role::BUTTON;
    auto keys = Gtk::EventControllerKey::create();
    keys->signal_key_pressed().connect(sigc::mem_fun(*this, &BoardView::navigate), false);
    add_controller(keys);
    // The window can retain the focused GObject beyond this C++ wrapper.
    property_has_focus().signal_changed().connect(sigc::track_object([this] {
        if (has_focus()) cursor_ = vm_.lastMove;
        cursorShown_ = false;
        describe();
        queue_draw();
    }, *this));
    retranslate();
    set_hexpand(true);
    set_vexpand(true);
    // UI-23: the board can never be squeezed to nothing (see kBoardMinPx).
    set_size_request(kBoardMinPx, kBoardMinPx);

    // PROTO-09: draw the eased overlay, not the raw one.
    renderer_.setAnimatedSearchOverlay(&overlayAnim_.shown());

    // Drawing callback.
    set_draw_func(sigc::mem_fun(*this, &BoardView::onDraw));

    // ── Mouse click ─────────────────────────────────────────────────────────
    auto clickCtrl = Gtk::GestureClick::create();
    clickCtrl->set_button(GDK_BUTTON_PRIMARY);
    clickCtrl->signal_released().connect(
        [this](int /*nPress*/, double x, double y) {
            Coord c = pixelToCoord(x, y, get_width(), get_height());
            cursorShown_ = false;
            if (c.isValid(vm_.boardSize)) {
                if (has_focus()) {
                    cursor_ = c;
                    describe();
                    queue_draw();
                }
                signal_move_clicked.emit(c);
            }
        });
    add_controller(clickCtrl);

    // ── Mouse motion (hover) ────────────────────────────────────────────────
    auto motionCtrl = Gtk::EventControllerMotion::create();
    motionCtrl->signal_motion().connect(
        [this](double x, double y) {
            Coord c = pixelToCoord(x, y, get_width(), get_height());
            if (c != vm_.hoverMove) {
                vm_.hoverMove = c;
                cursorShown_ = false;
                queue_draw();
            }
        });
    motionCtrl->signal_leave().connect(
        [this]() {
            vm_.hoverMove = Coord{};
            queue_draw();
        });
    add_controller(motionCtrl);

    // ── Tooltip (UX-08) ─────────────────────────────────────────────────────
    // Text is built by the view model; empty -> no tooltip. x/y are
    // widget-relative, same space as the mouse controllers above.
    set_has_tooltip(true);
    signal_query_tooltip().connect(
        [this](int x, int y, bool keyboard, const Glib::RefPtr<Gtk::Tooltip> &tooltip) {
            Coord c = keyboard ? cursor_ : pixelToCoord(x, y, get_width(), get_height());
            if (!c.isValid(vm_.boardSize)) return false;
            std::string text = vm_.tooltipFor(c);
            auto ranks = renderer_.rankDetail(c);
            if (!ranks.empty()) text += "\n" + ranks;
            if (text.empty()) return false;
            tooltip->set_text(text);
            return true;
        },
        false);
}

void BoardView::retranslate()
{
    gtk_accessible_update_property(GTK_ACCESSIBLE(gobj()), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
        i18n::tr("Use arrows to explore. Press Enter to play.").c_str(), -1);
    describe();
}

bool BoardView::navigate(guint key, guint, Gdk::ModifierType modifiers)
{
    if (!cursor_.isValid(vm_.boardSize) ||
        (modifiers & Gtk::Accelerator::get_default_mod_mask()) != Gdk::ModifierType{})
        return false;
    switch (key) {
    case GDK_KEY_Left:  cursor_.x = std::max(0, cursor_.x - 1); break;
    case GDK_KEY_Right: cursor_.x = std::min(vm_.boardSize - 1, cursor_.x + 1); break;
    case GDK_KEY_Up:    cursor_.y = std::max(0, cursor_.y - 1); break;
    case GDK_KEY_Down:  cursor_.y = std::min(vm_.boardSize - 1, cursor_.y + 1); break;
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
        // Never play on a point the user cannot see.
        if (!cursorShown_) return false;
        signal_move_clicked.emit(cursor_);
        return true;
    default: return false;
    }
    cursorShown_ = true;
    describe();
    queue_draw();
    return true;
}

void BoardView::describe()
{
    const int size = vm_.boardSize;
    if (!cursor_.isValid(size)) cursor_ = {size / 2, size / 2};
    auto name = i18n::tr("Game board");
    if (has_focus() && cursor_.isValid(size)) {
        name += " · " + tree_labels::coordinate(cursor_, size) + " · ";
        auto cell = i18n::tr("Empty");
        for (const auto &[point, stone] : vm_.stones)
            if (point == cursor_) cell = stone == Stone::Black ? i18n::tr("Black") : i18n::tr("White");
        name += cell;
        for (const auto &detail : {vm_.tooltipFor(cursor_), renderer_.rankDetail(cursor_)})
            if (!detail.empty()) name += " · " + detail;
    }
    if (name == accessibleName_) return;
    accessibleName_ = name;
    gtk_accessible_update_property(GTK_ACCESSIBLE(gobj()),
        GTK_ACCESSIBLE_PROPERTY_LABEL, name.c_str(), -1);
}

void BoardView::queueRedraw()
{
    if (has_focus() && (vm_.lastMove != lastMove_ || !cursor_.isValid(vm_.boardSize))) describe();
    overlayAnim_.setTarget(vm_.searchOverlay);
    // Nothing may linger over a stone that was just played on a tagged cell.
    overlayAnim_.dropFading([this](Coord c) { return vm_.isOccupied(c); });

    // One optional cue beside the overlay. A best mark takes priority
    // over the move halo, and unchanged snapshots never restart it.
    Coord best;
    for (const auto &mark : vm_.searchOverlay) {
        if (mark.isBest) {
            best = mark.pos;
            break;
        }
    }
    if (best != best_ || vm_.lastMove != lastMove_) {
        if (best.isValid(vm_.boardSize)) {
            if (best != best_) emphasis_.pulse(motion::bestMove);
        } else if (vm_.lastMove != lastMove_ && vm_.lastMove.isValid(vm_.boardSize)) {
            emphasis_.pulse(motion::selection);
        } else {
            emphasis_.snap();
        }
        best_ = best;
        lastMove_ = vm_.lastMove;
    }
    clock_.update(overlayAnim_.animating() || emphasis_.active());
    queue_draw();
}

void BoardView::onDraw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height)
{
    // Background handled by GTK native theme transparently.

    // UX-06: hand the renderer the widget's themed foreground colour so the
    // coordinate labels (drawn on the widget background, outside the wood
    // board) stay legible in both light and dark themes.
    Gdk::RGBA fg = get_color();
    renderer_.setCoordinateColor(fg.get_red(), fg.get_green(), fg.get_blue());
    const auto accent = theme::color(*this, "ranls_accent");
    renderer_.setCoordinateAccent(accent.get_red(), accent.get_green(), accent.get_blue());
    // UI-23: coordinate labels in the same family as the rest of the UI.
    renderer_.setLabelFontFamily(get_pango_context()->get_font_description().get_family());

    renderer_.setScaleFactor(get_scale_factor());
    renderer_.setEmphasis(best_, emphasis_.value());
    renderer_.draw(cr, width, height);
    if (cursorShown_ && has_focus() && cursor_.isValid(vm_.boardSize)) {
        // Dual outline remains distinct over wood, either stone and the last-move ring.
        const auto geo = renderer_.computeGeometry(width, height);
        cr->rectangle(geo.marginLeft + cursor_.x * geo.cellSize,
                      geo.marginTop + cursor_.y * geo.cellSize, geo.cellSize, geo.cellSize);
        cr->set_source_rgb(1, 1, 1);
        cr->set_line_width(4);
        cr->stroke_preserve();
        cr->set_source_rgb(0, 0, 0);
        cr->set_line_width(2);
        cr->stroke();
    }
}

Coord BoardView::pixelToCoord(double px, double py, int width, int height) const
{
    int bs = vm_.boardSize;
    if (bs <= 0) return {};

    // UX-04: geometry comes from the same BoardRenderer::computeGeometry()
    // call that draw() uses, so hit-testing can never silently disagree with
    // rendering (previously this function kept its own copy of the
    // cell-size/margin formula and its own kCoordMargin constant).
    BoardRenderer::Geometry geo = renderer_.computeGeometry(width, height);
    if (geo.cellSize <= 0.0) return {};

    int x = static_cast<int>((px - geo.marginLeft) / geo.cellSize);
    int y = static_cast<int>((py - geo.marginTop)  / geo.cellSize);

    if (x >= 0 && y >= 0 && x < bs && y < bs)
        return {x, y};
    return {};
}
