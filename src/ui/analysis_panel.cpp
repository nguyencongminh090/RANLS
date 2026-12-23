#include "analysis_panel.h"

#include "i18n/i18n.h"
#include "ui/section_tab.h"
#include "ui/win_graph_series.h"

#include <algorithm>
#include <cmath>
#include <limits>

// UX-06: the perspective/mode conversion lives in ui/win_graph_series.h
// (header-only, no gtkmm) so it can be unit-tested. `WinGraphData` is kept as
// a thin alias for the existing call sites below.
using WinGraphData = WinGraphSeries;

static WinGraphData toDisplayWinrate(const std::vector<double> &raw, WinGraphMode mode,
                                     EnginePlaysSide enginePlays)
{
    return buildWinGraphSeries(raw, mode, enginePlays);
}

AnalysisPanel::AnalysisPanel(GameState &gameState)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 0)
    , gameState_(gameState)
    , bannerClock_(*this, [this](double dt) {
        bool active = opacity_.advance(dt);
        paintBanner();
        return active;
    }, [this] {
        opacity_.snap();
        paintBanner();
    })
{
    add_css_class("analysis-panel");
    set_hexpand(true);
    set_vexpand(true);

    // ── Engine Status (always visible, fixed height) ────────────────────────
    append(engineStatus_);

    // ── Crash announcement banner (ENG-01) ──────────────────────────────────
    // No libadwaita linked in this build, so a crash is announced with an
    // inline dismissible banner instead of an Adw::Toast.
    auto *bannerBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    bannerBox->add_css_class("crash-banner");
    crashBannerLabel_.set_hexpand(true);
    crashBannerLabel_.set_xalign(0.0f);
    crashBannerLabel_.set_wrap(true);
    crashBannerLabel_.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    auto *dismissBtn = Gtk::make_managed<Gtk::Button>();
    dismissBtn_ = dismissBtn;
    dismissBtn->signal_clicked().connect([this]() { hideEngineCrashBanner(); });
    bannerBox->append(crashBannerLabel_);
    bannerBox->append(*dismissBtn);

    crashBannerRevealer_.set_child(*bannerBox);
    crashBannerRevealer_.set_transition_type(Gtk::RevealerTransitionType::NONE);
    revealBanner(false);
    append(crashBannerRevealer_);

    // Engine crashed → active announcement (not just a label flip).
    engineStatus_.signal_crashed.connect([this]() {
        showEngineCrashBanner(gameState_.engineConfig().enginePath);
    });

    // ── Upper section: WinGraph + PV ────────────────────────────────────────
    switcher_.set_stack(pages_);
    switcher_.set_halign(Gtk::Align::CENTER);
    pages_.set_transition_type(Gtk::StackTransitionType::CROSSFADE);
    pages_.set_transition_duration(motion::pageChange.milliseconds);
    switcher_.set_visible(false);
    pages_.set_visible(false);
    append(switcher_);
    append(pages_);
    upperBox_.append(winGraph_);
    upperBox_.append(pvView_);

    treePages_.add(treeNodeView_, "visual");
    treePages_.add(treeExplorer_, "table");
    treePages_.set_transition_type(Gtk::StackTransitionType::CROSSFADE);
    treePages_.set_transition_duration(motion::pageChange.milliseconds);
    treeHeader_.add_css_class("section-tabs");
    appendSectionTab(treeHeader_, visualTab_, "ranls-tree-symbolic", visualTabLabel_);
    appendSectionTab(treeHeader_, tableTab_, "ranls-line-symbolic", tableTabLabel_);
    toggleTree_.set_hexpand(true);
    toggleTree_.set_halign(Gtk::Align::END);
    treeHeader_.append(toggleTree_);
    treeBox_.append(treeHeader_);
    treeBox_.append(treePages_);
    treeBox_.add_css_class("bottom-panel");
    retranslate();

    // ── Vertical Paned: upper | lower ───────────────────────────────────────
    graphTreePaned_.set_orientation(Gtk::Orientation::VERTICAL);
    // Keep the resize gesture inside the handle, clear of the tree tabs.
    graphTreePaned_.set_wide_handle(true);
    graphTreePaned_.set_start_child(upperBox_);
    graphTreePaned_.set_end_child(treeBox_);
    graphTreePaned_.set_resize_start_child(true);
    graphTreePaned_.set_shrink_start_child(false);
    graphTreePaned_.set_resize_end_child(true);
    graphTreePaned_.set_shrink_end_child(false);
    graphTreePaned_.set_vexpand(true);

    append(graphTreePaned_);

    connectSignals();
}

// I18N-02: texts that live for the window's lifetime; re-applied on a language
// change. (A crash banner already on screen keeps its text until dismissed.)
void AnalysisPanel::retranslate()
{
    if (narrow_) {
        pages_.get_page(upperBox_)->set_title(i18n::tr("Analysis"));
        pages_.get_page(treeBox_)->set_title(i18n::tr("Tree"));
    }
    dismissBtn_->set_label(i18n::tr("Dismiss"));
    visualTabLabel_.set_text(i18n::tr("Tree"));
    tableTabLabel_.set_text(i18n::tr("Line"));
    auto title = [this](Gtk::Button &tab, Gtk::Widget &page, const std::string &name) {
        treePages_.get_page(page)->set_title(name);
        gtk_accessible_update_property(GTK_ACCESSIBLE(tab.gobj()),
            GTK_ACCESSIBLE_PROPERTY_LABEL, name.c_str(), -1);
    };
    title(visualTab_, treeNodeView_, i18n::tr("Visual (All Branches)"));
    title(tableTab_, treeExplorer_, i18n::tr("Table (Current Line)"));
    visualTab_.set_tooltip_text(i18n::tr("Shows the full variation tree, including all explored branches."));
    tableTab_.set_tooltip_text(
        i18n::tr("Shows only the current line: moves from the game start to the current position."));
    updateTreeHeader();
    engineStatus_.retranslate();
    pvView_.retranslate();
    winGraph_.retranslate();
    treeExplorer_.retranslate();
    treeExplorer_.update(gameState_.history(), gameState_.tree(), gameState_.board());
    treeNodeView_.update(gameState_.tree().root(), gameState_.currentPath(), gameState_.boardSize());
}

void AnalysisPanel::connectSignals()
{
    toggleTree_.signal_clicked().connect([this] { setTreeCollapsed(!treeCollapsed_); });
    auto selectTree = [this](Gtk::Widget &page) {
        const bool selected = treePages_.get_visible_child() == &page;
        if (!narrow_) treeCollapsed_ = selected && !treeCollapsed_;
        if (selected) updateTreeHeader();
        else treePages_.set_visible_child(page);
    };
    visualTab_.signal_clicked().connect([this, selectTree] { selectTree(treeNodeView_); });
    tableTab_.signal_clicked().connect([this, selectTree] { selectTree(treeExplorer_); });
    treePages_.property_visible_child().signal_changed().connect(
        sigc::mem_fun(*this, &AnalysisPanel::updateTreeHeader));

    // Engine analysis → update all sub-panels.
    gameState_.signal_engine_analysis.connect([this]() {
        engineStatus_.update(gameState_.engineStatus(), gameState_.pvLines(), gameState_.boardSize());
        pvView_.update(gameState_.pvLines(), gameState_.boardSize(), gameState_.board().sideToMove());
        auto data = toDisplayWinrate(gameState_.evalHistory(), gameState_.viewConfig().winGraphMode,
                                     gameState_.matchConfig().enginePlays);
        winGraph_.setData(data.black, data.white, gameState_.history().currentIndex(),
                          gameState_.viewConfig().winGraphMode);
    });

    // Analysis ticks only change table metrics. All structural changes,
    // including archive load, emit board_changed and rebuild the geometry.
    gameState_.signal_tree_updated.connect([this]() {
        // Table shows history of moves up to the current position.
        treeExplorer_.update(gameState_.history(), gameState_.tree(), gameState_.board());
    });

    // Board changes → update the WinGraph highlight and tree path.
    gameState_.signal_board_changed.connect([this]() {
        // UI-07: the PV list and engine-status readout belong to one specific
        // board position. Refresh them straight from gameState_ here rather
        // than relying on GameState::resetAnalysisState() choosing to emit
        // signal_engine_analysis — it early-returns (no emit) when the model
        // side is already empty (RT-01's `alreadyEmpty` guard), which left a
        // stale row on screen whenever the view outran the model (e.g. a
        // trailing engine line painted a PV for the old position after the
        // model had already been cleared). Every position-changing GameState
        // op runs resetAnalysisState() while !analyzing_, so pvLines() is
        // guaranteed empty by the time this fires; this call then guarantees
        // the panel drops to zero rows. In-place row reuse in PVView::update
        // keeps RT-03's hover preservation intact.
        pvView_.update(gameState_.pvLines(), gameState_.boardSize(), gameState_.board().sideToMove());
        engineStatus_.update(gameState_.engineStatus(), gameState_.pvLines(),
                             gameState_.boardSize());

        auto data = toDisplayWinrate(gameState_.evalHistory(), gameState_.viewConfig().winGraphMode,
                                     gameState_.matchConfig().enginePlays);
        winGraph_.setData(data.black, data.white, gameState_.history().currentIndex(),
                          gameState_.viewConfig().winGraphMode);
        // Update Table with the new position's history
        treeExplorer_.update(gameState_.history(), gameState_.tree(), gameState_.board());
        treeNodeView_.update(gameState_.tree().root(), gameState_.currentPath(), gameState_.boardSize());
    });

    gameState_.signal_config_changed.connect([this]() {
        auto data = toDisplayWinrate(gameState_.evalHistory(), gameState_.viewConfig().winGraphMode,
                                     gameState_.matchConfig().enginePlays);
        winGraph_.setData(data.black, data.white, gameState_.history().currentIndex(),
                          gameState_.viewConfig().winGraphMode);
    });

    // WinGraph click → jump to move.
    winGraph_.signal_move_jumped.connect([this](int moveIndex) {
        gameState_.gotoMove(moveIndex);
    });

    // Visual tree node click -> jump to that branch position.
    treeNodeView_.signal_node_clicked.connect([this](std::vector<Coord> path) {
        gameState_.gotoPath(path);
    });

    // Table row selection -> jump to that position (UI-02: parity with the
    // Visual tab's click-to-jump).
    treeExplorer_.signal_node_selected.connect([this](std::vector<Coord> path) {
        if (!gameState_.gotoPath(path))
            treeExplorer_.update(gameState_.history(), gameState_.tree(), gameState_.board());
    });
}

void AnalysisPanel::setReducedMotion(bool reduced)
{
    pages_.set_transition_type(reduced ? Gtk::StackTransitionType::NONE
                                       : Gtk::StackTransitionType::CROSSFADE);
    engineStatus_.setReducedMotion(reduced);
    treePages_.set_transition_type(pages_.get_transition_type());
    treeNodeView_.setReducedMotion(reduced);
    bannerClock_.setReduced(reduced);
    winGraph_.setReducedMotion(reduced);
}

void AnalysisPanel::revealBanner(bool show)
{
    // Commit interaction immediately, even while the notice fades out.
    crashBannerRevealer_.set_sensitive(show);
    crashBannerRevealer_.set_can_target(show);
    opacity_.to(show ? 1 : 0, show ? motion::noticeOpen : motion::noticeClose);
    bannerClock_.update(opacity_.active());
    paintBanner();
}

void AnalysisPanel::paintBanner()
{
    crashBannerRevealer_.set_opacity(opacity_.value());
    // A NONE revealer still contributes its child's minimum height while
    // closed. Remove it from layout as soon as the fade completes.
    const bool visible = opacity_.active() || opacity_.value() > 0;
    crashBannerRevealer_.set_reveal_child(visible);
    crashBannerRevealer_.set_visible(visible);
}

void AnalysisPanel::showEngineCrashBanner(const std::string &enginePath)
{
    std::string path = enginePath.empty() ? i18n::tr("(no engine path configured)") : enginePath;
    crashBannerLabel_.set_text(i18n::format(i18n::tr("Engine crashed: %s"), path));
    revealBanner(true);
}

void AnalysisPanel::hideEngineCrashBanner()
{
    revealBanner(false);
}

void AnalysisPanel::showInfoBanner(const std::string &message)
{
    crashBannerLabel_.set_text(message);
    revealBanner(true);
}

void AnalysisPanel::setTreeTabLabelsVisible(bool visible)
{
    visualTabLabel_.set_visible(visible);
    tableTabLabel_.set_visible(visible);
}

void AnalysisPanel::setTreeCollapsed(bool collapsed)
{
    treeCollapsed_ = collapsed;
    updateTreeHeader();
}

void AnalysisPanel::updateTreeHeader()
{
    // Narrow windows already dedicate a separate page to the tree.
    const bool folded = treeCollapsed_ && !narrow_;
    Gtk::Box &host = folded ? *this : treeBox_;
    if (treeHeader_.get_parent() != &host) {
        // Clear the old pane's focus chain before moving the focused button.
        auto *focus = gtk_widget_get_focus_child(GTK_WIDGET(treeHeader_.gobj()));
        if (focus) gtk_root_set_focus(gtk_widget_get_root(focus), nullptr);
        if (folded) {
            treeBox_.remove(treeHeader_);
            append(treeHeader_);
        } else {
            remove(treeHeader_);
            treeBox_.prepend(treeHeader_);
        }
        treeBox_.set_visible(!folded);
        if (focus) gtk_widget_grab_focus(focus);
    }
    visualTab_.set_active(!folded && treePages_.get_visible_child() == &treeNodeView_);
    tableTab_.set_active(!folded && treePages_.get_visible_child() == &treeExplorer_);
    toggleTree_.set_visible(!narrow_);
    toggleTree_.set_icon_name(folded ? "pan-up-symbolic" : "pan-down-symbolic");
    const auto label = folded ? i18n::tr("Expand tree") : i18n::tr("Collapse tree");
    toggleTree_.set_tooltip_text(label);
    gtk_accessible_update_property(GTK_ACCESSIBLE(toggleTree_.gobj()),
        GTK_ACCESSIBLE_PROPERTY_LABEL, label.c_str(), -1);
}

void AnalysisPanel::setLayout(bool narrow, bool wide)
{
    if (wide_ != wide) {
        wide_ = wide;
        winGraph_.set_size_request(-1, wide ? 160 : 120);
    }
    if (narrow_ == narrow) return;
    narrow_ = narrow;
    pvView_.setCompact(narrow);
    if (narrow) {
        graphTreePaned_.unset_start_child();
        graphTreePaned_.unset_end_child();
        pages_.add(upperBox_, "analysis", i18n::tr("Analysis"));
        pages_.add(treeBox_, "tree", i18n::tr("Tree"));
    } else {
        pages_.remove(upperBox_);
        pages_.remove(treeBox_);
        graphTreePaned_.set_start_child(upperBox_);
        graphTreePaned_.set_end_child(treeBox_);
    }
    graphTreePaned_.set_visible(!narrow);
    switcher_.set_visible(narrow);
    pages_.set_visible(narrow);
    updateTreeHeader();
}
