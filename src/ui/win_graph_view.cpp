#include "win_graph_view.h"
#include "theme.h"

#include "win_graph_bridge.h"

#include "i18n/i18n.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <iomanip>
#include <sstream>

// UI-23: kPadLMin is a floor; the real left pad (padL_) grows with the
// measured width of the "100%" axis label, which follows the desktop font.
static constexpr double kPadLMin = 40.0, kPadR = 10.0, kPadT = 10.0, kPadB = 20.0;

// UI-09: pair themed series colors with solid and dashed strokes, so
// the two sides remain distinguishable independently of hue.
// UI-09: the data line is the figure; the axis/grid scaffold stays subordinate
// (center line stays 1.0px at 0.5 alpha, labels theme-follow). Widths are in
// user-space units — GTK4 applies the device scale itself, no cr->scale() here,
// so these render crisp and identical (in logical px) on HiDPI.
static constexpr double kSeriesW      = 2.8;
static constexpr double kSeriesWWhite = 2.6;

WinGraphView::WinGraphView()
    : clock_(*this, [this](double dt) {
        queue_draw();
        return halo_.advance(dt);
    }, [this] {
        halo_.snap();
        queue_draw();
    })
{
    set_focusable(true);
    set_focus_on_click(false);
    property_accessible_role() = Gtk::Accessible::Role::BUTTON;
    auto keys = Gtk::EventControllerKey::create();
    keys->signal_key_pressed().connect(sigc::mem_fun(*this, &WinGraphView::navigate), false);
    add_controller(keys);
    // The window can retain the focused GObject beyond this C++ wrapper.
    property_has_focus().signal_changed().connect(sigc::track_object([this] {
        cursor_ = currentIndex_;
        hoverIndex_ = -1;
        describe();
        queue_draw();
    }, *this));
    retranslate();
    set_hexpand(true);
    set_vexpand(false);
    set_size_request(-1, 120);

    set_draw_func(sigc::mem_fun(*this, &WinGraphView::onDraw));

    // Click → jump to move.
    auto click = Gtk::GestureClick::create();
    click->set_button(GDK_BUTTON_PRIMARY);
    click->signal_released().connect(
        [this](int, double x, double) {
            if (blackData_.empty()) return;
            int w = get_width();
            double graphW = w - padL_ - kPadR;
            if (graphW <= 0) return;
            double step = graphW / std::max(1, static_cast<int>(blackData_.size()) - 1);
            int idx = std::clamp(static_cast<int>((x - padL_) / step + 0.5),
                                 0, static_cast<int>(blackData_.size()) - 1);
            signal_move_jumped.emit(idx);
        });
    add_controller(click);

    // Hover → show tooltip.
    auto motion = Gtk::EventControllerMotion::create();
    motion->signal_motion().connect(
        [this](double x, double) {
            if (blackData_.empty()) { hoverIndex_ = -1; queue_draw(); return; }
            int w = get_width();
            double graphW = w - padL_ - kPadR;
            if (graphW <= 0) return;
            double step = graphW / std::max(1, static_cast<int>(blackData_.size()) - 1);
            hoverIndex_ = std::clamp(static_cast<int>((x - padL_) / step + 0.5),
                                     0, static_cast<int>(blackData_.size()) - 1);
            queue_draw();
        });
    motion->signal_leave().connect([this]() { hoverIndex_ = -1; queue_draw(); });
    add_controller(motion);
}

void WinGraphView::retranslate()
{
    gtk_accessible_update_property(GTK_ACCESSIBLE(gobj()), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
        i18n::tr("Use arrows to inspect moves. Press Enter to jump.").c_str(), -1);
    describe();
    queue_draw();
}

std::string WinGraphView::sample(int index) const
{
    std::ostringstream tip;
    tip << i18n::format(i18n::tr("Move %d"), index + 1) << "  ";
    if (std::isfinite(blackData_[index]))
        tip << i18n::tr("Black") << " " << std::fixed << std::setprecision(1)
            << blackData_[index] * 100.0 << "%";
    else
        tip << i18n::tr("(no eval)");
    return tip.str();
}

void WinGraphView::describe()
{
    auto name = i18n::tr("Win rate graph");
    if (has_focus() && !blackData_.empty()) {
        cursor_ = std::clamp(cursor_, 0, int(blackData_.size()) - 1);
        name += " · " + sample(cursor_);
    }
    if (name == accessibleName_) return;
    accessibleName_ = name;
    gtk_accessible_update_property(GTK_ACCESSIBLE(gobj()),
        GTK_ACCESSIBLE_PROPERTY_LABEL, name.c_str(), -1);
}

bool WinGraphView::navigate(guint key, guint, Gdk::ModifierType modifiers)
{
    if (blackData_.empty() ||
        (modifiers & Gtk::Accelerator::get_default_mod_mask()) != Gdk::ModifierType{})
        return false;
    switch (key) {
    case GDK_KEY_Left:
    case GDK_KEY_Down: --cursor_; break;
    case GDK_KEY_Right:
    case GDK_KEY_Up: ++cursor_; break;
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
        signal_move_jumped.emit(cursor_);
        return true;
    default: return false;
    }
    hoverIndex_ = -1;
    describe();
    queue_draw();
    return true;
}

void WinGraphView::setData(const std::vector<double> &blackSeries,
                           const std::vector<double> &whiteSeries,
                           int currentMoveIndex,
                           WinGraphMode mode)
{
    const int i = currentMoveIndex;
    if (i < 0 || i >= static_cast<int>(blackSeries.size()) || !std::isfinite(blackSeries[i]))
        halo_.snap();
    else if (i != currentIndex_)
        halo_.pulse(motion::selection);
    else if (i >= static_cast<int>(blackData_.size()) || blackSeries[i] != blackData_[i])
        halo_.pulse(motion::graphSample);
    blackData_    = blackSeries;
    whiteData_    = whiteSeries;
    // Do not announce streaming changes. Re-read on focus or deliberate navigation.
    const bool moved = currentIndex_ != currentMoveIndex || blackSeries.empty();
    if (moved) cursor_ = currentMoveIndex;
    currentIndex_ = currentMoveIndex;
    if (has_focus() && (moved || cursor_ < 0 || cursor_ >= int(blackSeries.size()))) describe();
    mode_         = mode;
    clock_.update(halo_.active());
    queue_draw();
}

// UI-23: a Pango layout in the widget's own font at caption scale (0.85x)
// with tabular figures, so percentages line up and follow desktop text size.
Glib::RefPtr<Pango::Layout> WinGraphView::captionLayout(const Glib::ustring &text)
{
    auto layout = create_pango_layout(text);
    Pango::FontDescription fd = get_pango_context()->get_font_description();
    const int size = static_cast<int>(fd.get_size() * 0.85);
    if (fd.get_size_is_absolute()) fd.set_absolute_size(size);
    else                           fd.set_size(size);
    layout->set_font_description(fd);
    Pango::AttrList attrs;
    auto tnum = Pango::Attribute::create_attr_font_features("tnum 1");
    attrs.insert(tnum);
    layout->set_attributes(attrs);
    return layout;
}

void WinGraphView::onDraw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height)
{
    // UI-23: reserve room for the widest axis label at the current font size
    // (6px gap to the plot + 4px from the widget edge). Hit-testing reads the
    // same padL_, so clicks map to what was last drawn.
    {
        int lw = 0, lh = 0;
        captionLayout("100%")->get_pixel_size(lw, lh);
        padL_ = std::max(kPadLMin, lw + 10.0);
    }
    double graphW = width  - padL_ - kPadR;
    double graphH = height - kPadT - kPadB;

    // Background is now handled by GTK+ CSS / Native theme.

    if (graphW <= 0 || graphH <= 0) return;

    // 50% center line.
    const auto fg = get_color();
    theme::source(cr, fg, 0.28);
    cr->set_line_width(1.0);
    cr->move_to(padL_, kPadT + graphH * 0.5);
    cr->line_to(padL_ + graphW, kPadT + graphH * 0.5);
    cr->stroke();

    // UI-23: faint 0% / 100% bounds so the plot area reads as a chart frame.
    theme::source(cr, fg, 0.12);
    cr->move_to(padL_, kPadT + 0.5);          cr->line_to(padL_ + graphW, kPadT + 0.5);
    cr->move_to(padL_, kPadT + graphH - 0.5); cr->line_to(padL_ + graphW, kPadT + graphH - 0.5);
    cr->stroke();

    // UI-23: axis labels go through Pango in the widget's own (desktop) font
    // at caption scale, right-aligned against the plot and vertically centred
    // on their gridline -- they used Cairo's toy API at a fixed 9px, which
    // ignored the desktop font and text scaling.
    theme::source(cr, fg);
    auto axisLabel = [&](const char *text, double lineY) {
        auto layout = captionLayout(text);
        int lw = 0, lh = 0;
        layout->get_pixel_size(lw, lh);
        cr->move_to(padL_ - 6.0 - lw, lineY - lh / 2.0);
        layout->show_in_cairo_context(cr);
    };
    axisLabel("100%", kPadT);
    axisLabel("50%",  kPadT + graphH / 2);
    axisLabel("0%",   kPadT + graphH);

    // UX-01 / UI-08: no series yet. The axis scaffold above stays (it is
    // structural, not instructional) but the idle state renders with no
    // placeholder text — just a clean empty chart.
    if (blackData_.empty()) {
        if (has_focus()) {
            theme::source(cr, theme::color(*this, "ranls_focus"));
            cr->set_line_width(2);
            cr->rectangle(2, 2, width - 4, height - 4);
            cr->stroke();
        }
        return;
    }

    const auto black = theme::color(*this, "ranls_graph_black");
    const auto white = theme::color(*this, "ranls_graph_white");
    const auto marker = theme::color(*this, "ranls_error");

    // Legend below the axis, in the same perspectives as the plotted data.
    auto legend = captionLayout("━━ " + i18n::tr("Black") +
        (mode_ == WinGraphMode::BothSide ? "    ┄┄ " + i18n::tr("White") : ""));
    cr->move_to(padL_, kPadT + graphH + 2);
    legend->show_in_cairo_context(cr);
    cr->begin_new_path();

    // Plot line.
    int n = static_cast<int>(blackData_.size());
    double step = (n > 1) ? graphW / (n - 1) : 0;

    // UI-01: an unevaluated position is encoded as NaN (see GameState::
    // evalHistory / toDisplayWinrate). Break the line into disjoint
    // segments around any NaN run instead of interpolating through it or
    // silently plotting it as a confident 50%.
    cr->set_line_join(Cairo::Context::LineJoin::ROUND);
    cr->set_line_cap(Cairo::Context::LineCap::ROUND);

    // ANLZ-04 (pass 1): bridge every interior NaN run with ONE dashed, faint,
    // thin connector from the last real point before the gap to the first real
    // point after it. This softens UI-01's "disjoint segments around any NaN
    // run" so a residual ANLZ-01 gap no longer fragments the trace — but the
    // bridged ply is still unevaluated for every other purpose (no dot, hover
    // still "(no eval)", no synthesised 50%). Style must stay visually
    // subordinate to both the solid Black line and the UI-09 dashed White line:
    // narrower dash pitch than UI-09's {6,4}, series colour at 0.4 alpha (not
    // grey — grey would read as a guide), width <= the solid series width.
    // Separate stroke() so Cairo's dash state never bleeds into the solid runs.
    {
        auto bridges = computeGapBridges(blackData_);
        if (!bridges.empty()) {
            theme::source(cr, black, 0.4);
            cr->set_line_width(kSeriesW * 0.6);
            cr->set_dash(std::vector<double>{4.0, 3.0}, 0.0);
            for (const auto &b : bridges) {
                double xa = padL_ + b.first * step;
                double ya = kPadT + graphH * (1.0 - std::clamp(blackData_[b.first], 0.0, 1.0));
                double xb = padL_ + b.second * step;
                double yb = kPadT + graphH * (1.0 - std::clamp(blackData_[b.second], 0.0, 1.0));
                cr->move_to(xa, ya);
                cr->line_to(xb, yb);
            }
            cr->stroke();
            cr->unset_dash();
        }
    }

    // ANLZ-04 (pass 2): the existing solid-run loop, unchanged — real
    // consecutive-point segments stay solid, full width, full alpha.
    theme::source(cr, black);
    cr->set_line_width(kSeriesW);
    {
        bool penDown = false;
        for (int i = 0; i < n; ++i) {
            if (std::isnan(blackData_[i])) { penDown = false; continue; }
            double x = padL_ + i * step;
            double y = kPadT + graphH * (1.0 - std::clamp(blackData_[i], 0.0, 1.0));
            if (!penDown) { cr->move_to(x, y); penDown = true; }
            else          cr->line_to(x, y);
        }
        cr->stroke();
    }

    // UX-06: BothSide draws a second (White) perspective-correct line on top
    // of the Black line above. SingleSide passes an empty whiteData_ and only
    // the single Black-slot line is drawn. The size guard is kept so a
    // transient mismatch never indexes out of range.
    if (mode_ == WinGraphMode::BothSide && !whiteData_.empty()
        && whiteData_.size() == blackData_.size()) {
        // UX-03 / UI-09: the two series are told apart by hue (blue #1A73E8 vs
        // green #1E8E3E) AND by shape — the White line is dashed — so they stay
        // distinct under tritan-type CVD where the hue ΔE is small.
        // ANLZ-04 (pass 1, White): same subordinate dashed bridge over the
        // White series' interior NaN runs. Dash pitch {4,3} stays distinct
        // from this series' own UI-09 solid-run dash {6,4}.
        {
            auto bridges = computeGapBridges(whiteData_);
            if (!bridges.empty()) {
                theme::source(cr, white, 0.4);
                cr->set_line_width(kSeriesWWhite * 0.6);
                cr->set_dash(std::vector<double>{4.0, 3.0}, 0.0);
                for (const auto &b : bridges) {
                    double xa = padL_ + b.first * step;
                    double ya = kPadT + graphH * (1.0 - std::clamp(whiteData_[b.first], 0.0, 1.0));
                    double xb = padL_ + b.second * step;
                    double yb = kPadT + graphH * (1.0 - std::clamp(whiteData_[b.second], 0.0, 1.0));
                    cr->move_to(xa, ya);
                    cr->line_to(xb, yb);
                }
                cr->stroke();
                cr->unset_dash();
            }
        }

        theme::source(cr, white);
        cr->set_line_width(kSeriesWWhite);
        cr->set_dash(std::vector<double>{6.0, 4.0}, 0.0);
        bool penDown = false;
        for (int i = 0; i < n; ++i) {
            if (std::isnan(whiteData_[i])) { penDown = false; continue; }
            double x = padL_ + i * step;
            double y = kPadT + graphH * (1.0 - std::clamp(whiteData_[i], 0.0, 1.0));
            if (!penDown) { cr->move_to(x, y); penDown = true; }
            else          cr->line_to(x, y);
        }
        cr->stroke();
        cr->unset_dash();
    }

    // Current move highlight.
    if (currentIndex_ >= 0 && currentIndex_ < n) {
        double x = padL_ + currentIndex_ * step;
        // Vertical line.
        theme::source(cr, marker);
        cr->set_line_width(1.5);
        cr->move_to(x, kPadT);
        cr->line_to(x, kPadT + graphH);
        cr->stroke();

        // Dot — only for an actually-evaluated position; an unevaluated
        // current move gets no dot (its gap already reads as "no data").
        if (!std::isnan(blackData_[currentIndex_])) {
            double y = kPadT + graphH * (1.0 - std::clamp(blackData_[currentIndex_], 0.0, 1.0));
            if (halo_.active()) {
                theme::source(cr, marker, 0.55 * halo_.value());
                cr->arc(x, y, 8.0, 0, 2 * std::numbers::pi);
                cr->fill();
            }
            theme::source(cr, black);
            cr->arc(x, y, 4.0, 0, 2 * std::numbers::pi);
            cr->fill();
        }
    }

    if (has_focus() && cursor_ >= 0 && cursor_ < n) {
        theme::source(cr, theme::color(*this, "ranls_focus"));
        cr->set_line_width(2);
        cr->set_dash(std::vector<double>{4, 3}, 0);
        cr->rectangle(padL_ + cursor_ * step - 4, kPadT, 8, graphH);
        cr->stroke();
        cr->unset_dash();
    }
    const int inspected = has_focus() && hoverIndex_ < 0 ? cursor_ : hoverIndex_;
    // Hover tooltip.
    if (inspected >= 0 && inspected < n) {
        double x = padL_ + inspected * step;
        bool hasEval = !std::isnan(blackData_[inspected]);
        double y = hasEval
                        ? kPadT + graphH * (1.0 - std::clamp(blackData_[inspected], 0.0, 1.0))
                        : kPadT + graphH * 0.5;

        // Vertical guideline.
        theme::source(cr, fg, 0.3);
        cr->set_line_width(1.0);
        cr->move_to(x, kPadT);
        cr->line_to(x, kPadT + graphH);
        cr->stroke();

        // Tooltip box.
        const auto text = sample(inspected);

        // UI-23: Pango caption text (widget font) on a rounded inverse chip.
        auto layout = captionLayout(text);
        int lw = 0, lh = 0;
        layout->get_pixel_size(lw, lh);
        constexpr double kPadX = 6.0, kPadY = 3.0, kRad = 4.0;
        const double bw = lw + 2 * kPadX, bh = lh + 2 * kPadY;
        double bx = std::min(x + 8.0, width - bw - 4.0);
        double by = std::clamp(y - bh - 6.0, 0.0, std::max(0.0, height - bh));

        cr->begin_new_path();
        cr->arc(bx + bw - kRad, by + kRad,      kRad, -std::numbers::pi / 2, 0);
        cr->arc(bx + bw - kRad, by + bh - kRad, kRad, 0, std::numbers::pi / 2);
        cr->arc(bx + kRad,      by + bh - kRad, kRad, std::numbers::pi / 2, std::numbers::pi);
        cr->arc(bx + kRad,      by + kRad,      kRad, std::numbers::pi, 3 * std::numbers::pi / 2);
        cr->close_path();
        theme::source(cr, fg, 0.97);
        cr->fill();

        theme::source(cr, theme::color(*this, "ranls_surface"));
        cr->move_to(bx + kPadX, by + kPadY);
        layout->show_in_cairo_context(cr);
    }
}
