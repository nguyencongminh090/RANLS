#pragma once

#include "motion.h"
#include "model/game_state.h"
#include "engine/engine_controller.h"

#include <gtkmm.h>

#include <map>
#include <string>

/// Displays live engine statistics + engine on/off state.
class EngineStatusView : public Gtk::Box {
public:
    EngineStatusView();
    void requestPause() { pauseRequested_ = state_ == EngineController::EngineState::Analyzing; }
    void positionChanged();
    void setReducedMotion(bool reduced) { clock_.setReduced(reduced); }
    bool paused() const { return paused_; }
    bool disconnected() const { return disconnected_; }
    sigc::signal<void()> signal_settings;

    /// Update displayed values from an EngineStatus snapshot. `boardSize`
    /// must be the real current board size (PROTO-02) -- it drives the
    /// "Best:" coordinate label, which is otherwise wrong on any non-15
    /// board.
    void update(const EngineStatus &status, const std::vector<PVLine> &pvLines, int boardSize);

    /// Set engine state indicator. Renders not-started / starting / idle /
    /// thinking / stopping / crashed as visibly distinct states (ENG-01) —
    /// crashed is additionally announced via signal_crashed so the caller can
    /// raise an active notification (toast/banner), not just flip a label.
    void setEngineState(EngineController::EngineState state);

    /// Emitted whenever setEngineState() is called with EngineState::Crashed.
    /// No libadwaita is linked in this build (see CMakeLists.txt), so the
    /// active crash announcement is an inline banner in the analysis panel
    /// rather than an Adw::Toast — see AnalysisPanel::showEngineCrashBanner().
    sigc::signal<void()> signal_crashed;

    /// Signal emitted when the user clicks Start / Stop / Reload.
    sigc::signal<void()> signal_start;
    sigc::signal<void()> signal_stop;
    sigc::signal<void()> signal_reload;

    /// ANLZ-01: emitted when the user toggles the "Auto" (Analyze Mode) button.
    /// Carries the new desired state. Not emitted by setAnalyzeModeActive().
    sigc::signal<void(bool)> signal_analyze_mode_toggled;

    /// ANLZ-01: reflect the persisted / externally-changed Analyze Mode state
    /// onto the toggle button without firing signal_analyze_mode_toggled.
    void setAnalyzeModeActive(bool active);

    /// PROTO-03: the `set_status_field(name, value)` sink. `name` is chosen by
    /// the `.ptc` author and arbitrary, so it cannot reuse the 6 fixed stat
    /// members — this maintains a small dynamic name→label container, adding a
    /// label pair the first time a name is seen and updating it thereafter.
    void setStatusField(const std::string &name, const std::string &value);

    /// I18N-02: re-apply all translated texts (also called by the constructor).
    void retranslate();

private:
    void adaptControls(bool measure);
    void applyStateText(EngineController::EngineState state);
    EngineController::EngineState state_ = EngineController::EngineState::NotStarted;

    struct Readout {
        std::string compact, exact;
        void bind(Gtk::Label &label);
        void update(Gtk::Label &label, std::string shortValue, std::string fullValue);
    };
    Readout nodes_, speed_, time_;
    bool pauseRequested_ = false, paused_ = false, disconnected_ = false;
    Gtk::Box controls_{Gtk::Orientation::HORIZONTAL, 2};
    Gtk::Box stateDot_;
    Gtk::Button settings_;
    Gtk::Label labelState_;
    Gtk::Button btnStart_;
    Gtk::Button btnStop_;
    Gtk::Button btnReload_;
    Gtk::ToggleButton btnAnalyzeMode_;
    Gtk::Image startIcon_;
    Gtk::Label startLabel_, stopLabel_, reloadLabel_, settingsLabel_, autoLabel_;
    int labelledWidth_ = 0;
    Glib::RefPtr<Gtk::WidgetPaintable> stripSize_;
    bool suppressAnalyzeModeSignal_ = false;

    Gtk::Label labelDepth_;
    Gtk::Label labelNodes_;
    Gtk::Label labelNPS_;
    Gtk::Label labelTime_;
    Gtk::Label labelEval_;
    Gtk::Label labelBest_;
    Gtk::Label valueDepth_;
    Gtk::Label valueNodes_;
    Gtk::Label valueNPS_;
    Gtk::Label valueTime_;
    Gtk::Label valueEval_;
    Gtk::Label valueBest_;

    /// UI-23: the stat pairs (fixed and PROTO-03 dynamic) live in a FlowBox
    /// so they wrap onto further lines when the analysis panel is narrow,
    /// instead of a one-line row's width becoming the panel's minimum width
    /// (which squeezed the board, worst with the longer Vietnamese labels).
    Gtk::FlowBox                         &statsFlow_;
    // PROTO-03: name -> value label of each dynamic set_status_field pair.
    std::map<std::string, Gtk::Label *>   dynValues_;
    motion::Curve emphasis_;
    motion::Clock clock_;
};
