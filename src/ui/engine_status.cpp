#include "engine_status.h"
#include "analysis_display.h"

#include "i18n/i18n.h"

#include <glibmm/extraclassinit.h>
#include <iomanip>
#include <sstream>

namespace {
// FlowBox normally navigates selectable wrapper rows. With selection disabled
// it can report success on a non-focusable wrapper without moving focus.
// Route Tab through the actual controls, skipping hidden buttons and labels.
// gtkmm does not expose GtkWidgetClass::focus as a C++ virtual.
class ControlFlow : private Glib::ExtraClassInit, public Gtk::FlowBox {
public:
    ControlFlow()
        : Glib::ObjectBase("RanlsControlFlow")
        , Glib::ExtraClassInit([](void *klass, void *) { GTK_WIDGET_CLASS(klass)->focus = focus; })
    {}

private:
    static gboolean focus(GtkWidget *self, GtkDirectionType direction)
    {
        if (direction != GTK_DIR_TAB_FORWARD && direction != GTK_DIR_TAB_BACKWARD)
            return GTK_WIDGET_CLASS(g_type_class_peek_parent(GTK_WIDGET_GET_CLASS(self)))
                ->focus(self, direction);
        const bool forward = direction == GTK_DIR_TAB_FORWARD;
        auto *row = gtk_widget_get_focus_child(self);
        if (!row) row = forward ? gtk_widget_get_first_child(self) : gtk_widget_get_last_child(self);
        for (; row; row = forward ? gtk_widget_get_next_sibling(row) : gtk_widget_get_prev_sibling(row)) {
            auto *control = gtk_flow_box_child_get_child(GTK_FLOW_BOX_CHILD(row));
            if (control && gtk_widget_get_mapped(control) && gtk_widget_child_focus(control, direction))
                return TRUE;
        }
        return FALSE;
    }
};
}

static std::string formatTime(int64_t ms)
{
    if (ms < 1000)  return std::to_string(ms) + "ms";
    if (ms < 60000) {
        std::ostringstream s;
        s << std::fixed << std::setprecision(1) << (ms / 1000.0) << "s";
        return s.str();
    }
    int sec = static_cast<int>(ms / 1000);
    return std::to_string(sec / 60) + "m " + std::to_string(sec % 60) + "s";
}

static std::string coordStr(Coord c, int boardSize)
{
    if (!c.isValid(boardSize)) return "-";
    return std::string(1, 'A' + c.x) + std::to_string(boardSize - c.y);
}

// ═════════════════════════════════════════════════════════════════════════════
EngineStatusView::EngineStatusView()
    : Gtk::Box(Gtk::Orientation::VERTICAL, 6)
    , statsFlow_(*Gtk::make_managed<ControlFlow>())
    , clock_(*this, [this](double dt) {
        const bool active = emphasis_.advance(dt);
        labelState_.set_opacity(1. - 0.16 * emphasis_.value());
        return active;
    }, [this] {
        emphasis_.snap();
        labelState_.set_opacity(1.);
    })
{
    add_css_class("engine-status");

    // ── Engine state indicator + controls ────────────────────────────────────
    auto *stateBox = Gtk::make_managed<ControlFlow>();
    stateBox->set_selection_mode(Gtk::SelectionMode::NONE);
    stateBox->set_min_children_per_line(1);
    stateBox->set_max_children_per_line(6);
    stateBox->set_halign(Gtk::Align::START);
    settings_.signal_clicked().connect([this] { signal_settings.emit(); });

    labelState_.set_margin_end(4);

    btnStart_.signal_clicked().connect([this]() { signal_start.emit(); });

    btnStop_.signal_clicked().connect([this]() { signal_stop.emit(); });

    btnReload_.signal_clicked().connect([this]() { signal_reload.emit(); });

    // ANLZ-01: continuous "Analyze Mode" toggle. When active, MainWindow
    // re-analyses the current position after every position change.
    btnAnalyzeMode_.signal_toggled().connect([this]() {
        if (suppressAnalyzeModeSignal_) return;
        signal_analyze_mode_toggled.emit(btnAnalyzeMode_.get_active());
    });

    stateBox->append(labelState_);
    stateBox->append(btnStart_);
    stateBox->append(btnStop_);
    stateBox->append(btnReload_);
    stateBox->append(settings_);
    stateBox->append(btnAnalyzeMode_);
    for (auto *child = stateBox->get_first_child(); child; child = child->get_next_sibling())
        child->set_focusable(false);
    // UI-23: two rows -- engine state + controls on top, the stats FlowBox
    // underneath. The FlowBox is height-for-width; nested inside a
    // HORIZONTAL box (the old single-row layout) GTK's width/height
    // negotiation disagreed by 1px and logged "Trying to measure ... for
    // width of N, but it needs at least N+1" on every frame.
    append(*stateBox);

    // ── Stats ────────────────────────────────────────────────────────────────
    // UI-23: wrapping container (see statsFlow_ in the header).
    statsFlow_.add_css_class("engine-stats");
    statsFlow_.set_selection_mode(Gtk::SelectionMode::NONE);
    statsFlow_.set_homogeneous(false);
    statsFlow_.set_column_spacing(12);
    statsFlow_.set_row_spacing(2);
    statsFlow_.set_min_children_per_line(1);
    statsFlow_.set_max_children_per_line(16);
    statsFlow_.set_hexpand(true);
    append(statsFlow_);
    statsFlow_.set_visible(false);

    auto addPair = [this](Gtk::Label &key, Gtk::Label &val) {
        key.add_css_class("label-key");
        val.add_css_class("label-value");
        val.set_text("-");

        auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
        box->append(key);
        box->append(val);
        statsFlow_.append(*box);
        // Read-only readouts: keep the FlowBoxChild wrappers out of Tab order.
        if (auto *child = box->get_parent()) child->set_focusable(false);
    };

    addPair(labelDepth_, valueDepth_);
    addPair(labelNodes_, valueNodes_);
    addPair(labelNPS_,   valueNPS_);
    addPair(labelTime_,  valueTime_);
    addPair(labelEval_,  valueEval_);
    addPair(labelBest_,  valueBest_);


    nodes_.bind(valueNodes_);
    speed_.bind(valueNPS_);
    time_.bind(valueTime_);
    update({}, {}, 15);
    retranslate();
}

// I18N-02: all fixed texts of the view; also re-run on a language change.
void EngineStatusView::retranslate()
{
    labelDepth_.set_text(i18n::tr("Depth"));
    labelNodes_.set_text(i18n::tr("Nodes"));
    labelNPS_.set_text(i18n::tr("NPS:"));
    labelTime_.set_text(i18n::tr("Time"));
    labelEval_.set_text(i18n::tr("Eval:"));
    labelBest_.set_text(i18n::tr("Best:"));
    btnAnalyzeMode_.set_label(i18n::tr("Analyze Mode"));
    settings_.set_label(i18n::tr("Settings"));
    btnStop_.set_label(i18n::tr("Stop engine"));
    btnReload_.set_label(i18n::tr("Restart"));
    btnAnalyzeMode_.set_tooltip_text(i18n::tr("Analyze Mode: continuously analyse every position"));
    btnStart_.set_tooltip_text(i18n::tr("Start Engine"));
    btnStop_.set_tooltip_text(i18n::tr("Stop Engine"));
    btnReload_.set_tooltip_text(i18n::tr("Reload Engine"));
    applyStateText(state_);
}

void EngineStatusView::setStatusField(const std::string &name, const std::string &value)
{
    statsFlow_.set_visible(true);
    auto it = dynValues_.find(name);
    if (it != dynValues_.end()) {
        it->second->set_text(value);
        return;
    }

    auto *key = Gtk::make_managed<Gtk::Label>(name + ":");
    key->add_css_class("label-key");
    auto *val = Gtk::make_managed<Gtk::Label>(value);
    val->add_css_class("label-value");

    // UI-23: each dynamic pair is its own FlowBox child so it wraps like the
    // fixed stats (one shared row would widen the panel's minimum again).
    auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
    box->add_css_class("engine-status-dynamic");
    box->append(*key);
    box->append(*val);
    statsFlow_.append(*box);
    if (auto *child = box->get_parent()) child->set_focusable(false);

    dynValues_.emplace(name, val);
}

void EngineStatusView::setAnalyzeModeActive(bool active)
{
    if (btnAnalyzeMode_.get_active() == active) return;
    suppressAnalyzeModeSignal_ = true;
    btnAnalyzeMode_.set_active(active);
    suppressAnalyzeModeSignal_ = false;
}

void EngineStatusView::update(const EngineStatus &s, const std::vector<PVLine> &pvLines, int boardSize)
{
    const PVLine *bestPv = !pvLines.empty() && !pvLines[0].moves.empty() ? &pvLines[0] : nullptr;

    bool data = bestPv || s.depth || s.nodes || s.timeMs || s.nps || !s.evalText.empty()
                || s.mateStep || s.winrate != 0.5 || s.bestMove.isValid(boardSize);
    for (auto *label : {&valueDepth_, &valueNodes_, &valueNPS_, &valueTime_, &valueEval_, &valueBest_})
        label->get_parent()->get_parent()->set_visible(data);
    statsFlow_.set_visible(data || !dynValues_.empty());
    if (!data) return;

    std::string depthText = std::to_string(s.depth);
    if (s.selDepth > 0) depthText += "/" + std::to_string(s.selDepth);
    valueDepth_.set_text(depthText);
    nodes_.update(valueNodes_, analysis_display::compact(s.nodes), std::to_string(s.nodes));
    speed_.update(valueNPS_, analysis_display::compact(s.nps) + "/s", std::to_string(s.nps) + "/s");
    time_.update(valueTime_, formatTime(s.timeMs), std::to_string(s.timeMs) + "ms");

    valueEval_.set_text(bestPv ? analysis_display::evaluation(bestPv->score, bestPv->mateStep, bestPv->evalText)
                               : analysis_display::evaluation(s.winrate, s.mateStep, s.evalText));

    Coord bestMove = bestPv ? bestPv->moves.front() : s.bestMove;
    valueBest_.set_text(coordStr(bestMove, boardSize));
}

void EngineStatusView::setEngineState(EngineController::EngineState state)
{
    using State = EngineController::EngineState;
    if (state_ == state) return;
    disconnected_ = state_ == State::Starting && state == State::NotStarted;
    paused_ = pauseRequested_ && state == State::Idle;
    pauseRequested_ = false;
    emphasis_.pulse(motion::engineState);
    clock_.update(emphasis_.active());
    state_ = state;
    applyStateText(state);
#if GTK_CHECK_VERSION(4, 14, 0)
    // Only real state transitions reach here, never metric ticks or language refreshes.
    gtk_accessible_announce(GTK_ACCESSIBLE(labelState_.gobj()), labelState_.get_text().c_str(),
                            GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_MEDIUM);
#endif
    if (state == EngineController::EngineState::Crashed)
        signal_crashed.emit();
}

void EngineStatusView::applyStateText(EngineController::EngineState state)
{
    static const char *kAllClasses[] = {
        "engine-off", "engine-starting", "engine-on", "engine-thinking",
        "engine-stopping", "engine-crashed",
    };
    for (const char *cls : kAllClasses) labelState_.remove_css_class(cls);

    using State = EngineController::EngineState;
    const bool failed = disconnected_ || state == State::Crashed;
    const bool off = state == State::NotStarted || state == State::Crashed;
    const bool running = state == State::Idle || state == State::Analyzing;
    btnStart_.set_visible(off);
    btnStart_.set_label(disconnected_ ? i18n::tr("Reconnect") :
                        failed ? i18n::tr("Restart") : i18n::tr("Start engine"));
    btnStop_.set_visible(running);
    btnReload_.set_visible(running);
    settings_.set_visible(failed);
    labelState_.remove_css_class("engine-disconnected");
    labelState_.set_tooltip_text(paused_ ? i18n::tr("Analyze again starts a new search.") : "");
    switch (state) {
        case EngineController::EngineState::NotStarted:
            labelState_.set_text(disconnected_ ? i18n::tr("⊘ Disconnected") : i18n::tr("◌ Off"));
            labelState_.add_css_class(disconnected_ ? "engine-disconnected" : "engine-off");
            break;
        case EngineController::EngineState::Starting:
            labelState_.set_text(i18n::tr("⌛ Starting…"));
            labelState_.add_css_class("engine-starting");
            break;
        case EngineController::EngineState::Idle:
            labelState_.set_text(paused_ ? i18n::tr("Ⅱ Paused") : i18n::tr("✓ Idle"));
            labelState_.add_css_class(paused_ ? "engine-starting" : "engine-on");
            break;
        case EngineController::EngineState::Analyzing:
            labelState_.set_text(i18n::tr("◔ Analyzing"));
            labelState_.add_css_class("engine-thinking");
            break;
        case EngineController::EngineState::Stopping:
            labelState_.set_text(i18n::tr("■ Stopping…"));
            labelState_.add_css_class("engine-stopping");
            break;
        case EngineController::EngineState::Crashed:
            labelState_.set_text(i18n::tr("ϟ Crashed"));
            labelState_.add_css_class("engine-crashed");
            break;
    }
}

void EngineStatusView::positionChanged()
{
    pauseRequested_ = false;
    if (!paused_) return;
    paused_ = false;
    applyStateText(state_);
}

void EngineStatusView::Readout::bind(Gtk::Label &label)
{
    // GTK gives keyboard focus only to selectable labels.
    label.set_selectable(true);
    // The window can retain the focused GObject beyond its C++ wrapper.
    label.property_has_focus().signal_changed().connect(sigc::track_object([this, &label] {
        label.set_text(label.has_focus() ? exact : compact);
    }, label));
}

void EngineStatusView::Readout::update(Gtk::Label &label, std::string shortValue,
                                      std::string fullValue)
{
    if (compact == shortValue && exact == fullValue) return;
    compact = std::move(shortValue);
    exact = std::move(fullValue);
    label.set_tooltip_text(exact);
    label.set_text(label.has_focus() ? exact : compact);
}
