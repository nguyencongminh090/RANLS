#pragma once

#include "engine_status.h"
#include "pv_view.h"
#include "tree_explorer.h"
#include "tree_node_view.h"
#include "win_graph_view.h"
#include "model/game_state.h"

#include <gtkmm.h>

/// Right-column container stacking: EngineStatus | WinGraph | PV View | TreeNodeView | TreeExplorer.
class AnalysisPanel : public Gtk::Box {
public:
    explicit AnalysisPanel(GameState &gameState);

    /// Access sub-components for signal wiring.
    EngineStatusView &engineStatus() { return engineStatus_; }
    WinGraphView     &winGraph()     { return winGraph_; }
    PVView           &pvView()       { return pvView_; }
    TreeExplorer     &tree()         { return treeExplorer_; }
    TreeNodeView     &treeNodeView() { return treeNodeView_; }

    /// Actively announce an engine crash (ENG-01). No libadwaita is linked in
    /// this build (see CMakeLists.txt), so this is an inline dismissible
    /// banner rather than an Adw::Toast.
    void showEngineCrashBanner(const std::string &enginePath);
    void hideEngineCrashBanner();
    void setReducedMotion(bool reduced);

    /// Persistent, dismissible engine failure details.
    void showInfoBanner(const std::string &message);

    /// I18N-02: re-apply translated texts after a language change.
    void retranslate();
    void setLayout(bool narrow, bool wide);
    void setTreeTabLabelsVisible(bool visible);
    void setTreeCollapsed(bool collapsed);
    bool treeCollapsed() const { return treeCollapsed_; }
    Gtk::Paned &split() { return graphTreePaned_; }

private:
    friend struct RanlsUir05Probe;
    friend struct RanlsUir06Probe;
    friend struct RanlsUir02Probe;  // widget tests
    void connectSignals();
    void updateTreeHeader();
    void revealBanner(bool show);
    void paintBanner();

    motion::Curve opacity_;

    GameState &gameState_;

    EngineStatusView engineStatus_;

    // ── Crash announcement banner ───────────────────────────────────────────
    Gtk::Revealer crashBannerRevealer_;
    Gtk::Label    crashBannerLabel_;
    Gtk::Button  *dismissBtn_ = nullptr;
    WinGraphView     winGraph_;
    PVView           pvView_;
    TreeNodeView     treeNodeView_;
    TreeExplorer     treeExplorer_;
    Gtk::Box upperBox_{Gtk::Orientation::VERTICAL};
    Gtk::Stack pages_;
    Gtk::StackSwitcher switcher_;
    bool narrow_ = false;
    bool wide_ = false;
    Gtk::Paned       graphTreePaned_;   // WinGraph+PV | TreeViews split
    Gtk::Box         treeBox_{Gtk::Orientation::VERTICAL};
    Gtk::Stack       treePages_;
    Gtk::Box         treeHeader_;
    Gtk::ToggleButton visualTab_, tableTab_;
    Gtk::Label       visualTabLabel_, tableTabLabel_;
    Gtk::Button      toggleTree_;
    bool             treeCollapsed_ = false;
    motion::Clock    bannerClock_;
};
