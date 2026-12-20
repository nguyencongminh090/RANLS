#pragma once

#include "motion.h"

#include "board_renderer.h"
#include "model/board_view_model.h"
#include "model/search_overlay_animator.h"

#include <gtkmm.h>

/// GTK widget wrapping the board DrawingArea.
/// Handles mouse input and delegates rendering to BoardRenderer.
class BoardView : public Gtk::DrawingArea {
public:
    explicit BoardView(BoardViewModel &viewModel);

    /// Request a redraw of the board. Call after every BoardViewModel::update():
    /// it is also where the eased search overlay picks up its new target.
    void queueRedraw();
    void setCandidates(const std::vector<PVLine> &lines) { renderer_.setCandidates(lines); }

    /// Signal emitted when the user clicks a valid board coordinate.
    sigc::signal<void(Coord)> signal_move_clicked;

    void setReducedMotion(bool reduced) { clock_.setReduced(reduced); }

    void retranslate();

private:
    bool navigate(guint key, guint, Gdk::ModifierType modifiers);
    void describe();
    std::string accessibleName_;
    Coord cursor_;
    /// UI-27: the keyboard cursor is drawn, and Enter plays, only after an arrow
    /// key. Pointer movement, a click or losing focus hides it again.
    bool cursorShown_ = false;

    friend struct RanlsUir02Probe;  // widget tests
    friend struct RanlsUi27Probe;
    void onDraw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height);

    // ── Input ───────────────────────────────────────────────────────────────
    Coord pixelToCoord(double px, double py, int width, int height) const;

    BoardViewModel &vm_;
    BoardRenderer   renderer_;

    SearchOverlayAnimator overlayAnim_;
    Coord best_, lastMove_;
    motion::Curve emphasis_;
    motion::Clock clock_;
};
