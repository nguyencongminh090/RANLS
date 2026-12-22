#pragma once

#include "motion.h"

#include "model/config.h"

#include <gtkmm.h>
#include <sigc++/sigc++.h>
#include <vector>

/// Custom DrawingArea rendering a win-rate line graph.
/// X-axis = move number, Y-axis = win probability.
class WinGraphView : public Gtk::DrawingArea {
public:
    WinGraphView();

    /// Update the graph data.
    void setData(const std::vector<double> &blackSeries,
                 const std::vector<double> &whiteSeries,
                 int currentMoveIndex,
                 WinGraphMode mode);

    /// Signal emitted when the user clicks on the graph to jump to a move.
    sigc::signal<void(int)> signal_move_jumped;

    void setReducedMotion(bool reduced) { clock_.setReduced(reduced); }

    void retranslate();

private:
    bool navigate(guint key, guint, Gdk::ModifierType modifiers);
    void describe();
    std::string accessibleName_;
    int cursor_ = -1;
    std::string sample(int index) const;

    friend struct RanlsUir05Probe;
    friend struct RanlsUir02Probe;  // widget tests
    motion::Curve halo_;
    motion::Clock clock_;
    void onDraw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height);
    Glib::RefPtr<Pango::Layout> captionLayout(const Glib::ustring &text);

    std::vector<double> blackData_;
    std::vector<double> whiteData_;
    int                 currentIndex_ = -1;
    int                 hoverIndex_   = -1;
    double              padL_         = 40.0;  ///< UI-23: left pad, sized to the axis labels each draw.
    WinGraphMode        mode_         = WinGraphMode::BothSide;
};
