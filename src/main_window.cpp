#include "main_window.h"

#include "command/palette_recent.h"
#include "i18n/i18n.h"
#include "ui/palette_catalog.h"
#include "model/game_file_service.h"
#include "model/settings_storage.h"
#include "ui/about_dialog.h"
#include "ui/confirm_dialog.h"
#include "ui/language_setting.h"
#include "ui/section_tab.h"
#include "ui/settings_dialog.h"
#include "ui/theme.h"
#include "ui/workspace_layout.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <unordered_map>

// UX-03: icon-only glyph buttons need both a hover tooltip (sighted users)
// and an accessible name (screen readers). set_tooltip_text() alone does
// NOT populate the accessible name in GTK4 -- Gtk::Accessible::Property::
// LABEL must be set explicitly too. See EngineStatusView's btnStart_/
// btnStop_/btnReload_ (src/ui/engine_status.cpp) for the existing in-repo
// pattern this mirrors (that widget only calls set_tooltip_text(), so the
// accessible-label half is the new part introduced here).
static void setButtonTooltipAndLabel(Gtk::Widget &button, const Glib::ustring &text)
{
    button.set_tooltip_text(text);
    Glib::Value<Glib::ustring> value;
    value.init(value.value_type());
    value.set(text);
    button.update_property(Gtk::Accessible::Property::LABEL, value);
}

static std::string trim(const std::string &s)
{
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

static std::string upper(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

static bool hotkeyMatches(const std::string &specRaw, guint keyval, Gdk::ModifierType state)
{
    std::string spec = upper(trim(specRaw));
    if (spec.empty()) return false;

    bool wantCtrl = spec.find("CTRL+") != std::string::npos;
    bool wantShift = spec.find("SHIFT+") != std::string::npos;
    bool wantAlt = spec.find("ALT+") != std::string::npos;
    spec.erase(0, spec.rfind('+') == std::string::npos ? 0 : spec.rfind('+') + 1);

    bool hasCtrl = (state & Gdk::ModifierType::CONTROL_MASK) != Gdk::ModifierType(0);
    bool hasShift = (state & Gdk::ModifierType::SHIFT_MASK) != Gdk::ModifierType(0);
    bool hasAlt = (state & Gdk::ModifierType::ALT_MASK) != Gdk::ModifierType(0);

    if (wantCtrl != hasCtrl || wantShift != hasShift || wantAlt != hasAlt) return false;

    if (spec == "ESC" || spec == "ESCAPE") return keyval == GDK_KEY_Escape;
    if (spec == "SPACE") return keyval == GDK_KEY_space;

    if (spec.size() == 2 && spec[0] == 'F' && std::isdigit(static_cast<unsigned char>(spec[1]))) {
        int fn = spec[1] - '0';
        return keyval == static_cast<guint>(GDK_KEY_F1 + (fn - 1));
    }
    if (spec.size() == 3 && spec[0] == 'F' && std::isdigit(static_cast<unsigned char>(spec[1]))
        && std::isdigit(static_cast<unsigned char>(spec[2]))) {
        int fn = (spec[1] - '0') * 10 + (spec[2] - '0');
        if (fn >= 10 && fn <= 12) {
            return keyval == static_cast<guint>(GDK_KEY_F1 + (fn - 1));
        }
    }

    if (spec.size() == 1) {
        guint want = gdk_unicode_to_keyval(static_cast<guint32>(std::tolower(spec[0])));
        guint got  = gdk_keyval_to_lower(keyval);
        return want == got;
    }
    return false;
}

// ═════════════════════════════════════════════════════════════════════════════
MainWindow::MainWindow()
    : boardViewModel_(gameState_)
    , controller_(gameState_, engine_)
    , coordinator_(gameState_, controller_,
                   [](std::function<void()> fn) {
                       Glib::signal_idle().connect_once(std::move(fn));
                   })
    , boardView_(boardViewModel_)
    , analysisPanel_(gameState_)
    , bottomPanel_()
{
    set_title(kAppDisplayName);
    layout_ = ui_preferences::loadLayout(SettingsStorage::settingsFilePath().parent_path() / "rapfi-gui.ui");
    // GTK picks the monitor. Bound stale sizes when moving to a smaller display.
    auto monitors = get_display()->get_monitors();
    int maxWidth = 0, maxHeight = 0;
    for (guint i = 0; i < monitors->get_n_items(); ++i) {
        auto monitor = std::dynamic_pointer_cast<Gdk::Monitor>(monitors->get_object(i));
        Gdk::Rectangle bounds;
        monitor->get_geometry(bounds);
        maxWidth = std::max(maxWidth, bounds.get_width());
        maxHeight = std::max(maxHeight, bounds.get_height());
    }
    if (maxWidth) layout_.width = std::min(maxWidth, layout_.width);
    if (maxHeight) layout_.height = std::min(maxHeight, layout_.height);
    set_default_size(layout_.width, layout_.height);
    if (layout_.maximized) maximize();

    buildMenuBar();
    buildToolbar();
    adaptHeader(layout_.width);
    buildLayout();

    commandDispatcher_ = std::make_unique<CommandDispatcher>(CommandContext{
        .gameState = gameState_,
        .controller = controller_,
        .print = [this](const std::string &line) { bottomPanel_.appendRecv("Output", line); },
        .clearConsole = [this]() { bottomPanel_.clearEngineLog(); },
    });

    // CONS-01: feed the Engine Log command entry's AutoComplete from the live
    // command registry. Providers are re-queried on every popover-open so a
    // post-syncExtensionCommands() `.ptc` set is picked up without a restart.
    bottomPanel_.setCommandNameProvider([this]() -> std::vector<std::string> {
        return commandDispatcher_ ? commandDispatcher_->registeredNames()
                                  : std::vector<std::string>{};
    });
    bottomPanel_.setCommandUsageProvider([this](const std::string &name) -> std::string {
        return commandDispatcher_ ? commandDispatcher_->commandUsage(name) : std::string{};
    });

    connectSignals();

    // UI-03: seed the persistent rule indicator once at startup so it never
    // starts out blank before the first setRule() call.
    updateRuleLabel();

    // I18N-02: re-read every long-lived text whenever the UI language changes.
    languageListener_ = i18n::addLanguageListener([this]() { refreshTranslatedUi(); });

    // Load persisted user settings (with defaults fallback).
    auto saved = SettingsStorage::load();
    gameState_.setEngineConfig(saved.engine);
    gameState_.setViewConfig(saved.view);
    gameState_.setMatchConfig(saved.match);
    syncEnginePlaysMenu();
    retranslateToolbar();
    updateCaption();
    syncAnalyzeModeMenu();  // ANLZ-01: reflect persisted analyzeMode onto both toggle surfaces
    syncSearchOverlayMenu(); // PROTO-06: reflect persisted overlay toggles onto the View menu

    // STATE-04: restore the last-selected rule (global preference) and the
    // persisted new-game board size. The board is empty at startup so the
    // newGame() call here discards nothing. The engine is not started until
    // the user first analyzes; onStartAnalysis() issues sendConfig() right
    // after startEngine(), so the engine sees the restored size/rule then.
    gameState_.setRule(saved.setup.rule);
    if (saved.setup.boardSize != gameState_.boardSize())
        gameState_.newGame(saved.setup.boardSize);

    // UX-06: apply the persisted theme explicitly at startup (independent of
    // the signal_config_changed path above, so it holds even if the wiring
    // order changes).
    theme::apply(gameState_.viewConfig().theme);

    // Global hotkeys from ViewConfig.
    auto keyCtrl = Gtk::EventControllerKey::create();
    keyCtrl->signal_key_pressed().connect([this](guint keyval, guint, Gdk::ModifierType state) {
        const auto &v = gameState_.viewConfig();
        if (hotkeyMatches(v.hotkeyAnalyze, keyval, state)) { onStartAnalysis(); return true; }
        if (hotkeyMatches(v.hotkeyStop, keyval, state)) { onStopAnalysis(); return true; }
        if (hotkeyMatches(v.hotkeyUndo, keyval, state)) { onUndo(); return true; }
        if (hotkeyMatches(v.hotkeyRedo, keyval, state)) { onRedo(); return true; }
        if (hotkeyMatches(v.hotkeyNewGame, keyval, state)) { onNewGame(); return true; }
        // PAL-02: Ctrl+K opens (or closes) the command palette. Same controller as
        // the hotkeys above on purpose — one key controller per widget.
        if (hotkeyMatches("Ctrl+K", keyval, state)) { onCommandPalette(); return true; }
        return false;
    }, false);
    add_controller(keyCtrl);

    // RT-01: coalesce engine analysis UI updates to a bounded ~13 Hz instead
    // of one full rebuild per parsed engine line. GameState::setAnalysisData
    // marks a dirty flag; this tick consumes it. Search completion / stop
    // still flush immediately via EngineController (see engine_controller.cpp).
    analysisTickConn_ = Glib::signal_timeout().connect(
        [this]() { gameState_.tickAnalysis(); return true; }, 75);
}

MainWindow::~MainWindow()
{
    // Unmapping can emit pointer-leave callbacks that redraw child widgets.
    // Run them before their C++ wrappers are destroyed.
    if (get_mapped()) hide();
    i18n::removeLanguageListener(languageListener_);
    analysisTickConn_.disconnect();
}

// ─── Menu bar (Gio::Menu + PopoverMenuBar) ───────────────────────────────────
void MainWindow::buildMenuBar()
{
    // Register actions on the window action group.
    auto addAction = [this](const char *name, auto callback) {
        auto action = Gio::SimpleAction::create(name);
        action->signal_activate().connect(
            [this, callback](const Glib::VariantBase &) { (this->*callback)(); });
        add_action(action);
    };

    addAction("new-game",   &MainWindow::onNewGame);
    addAction("load-game",  &MainWindow::onLoadGame);
    addAction("save-game",  &MainWindow::onSaveGame);
    addAction("quit",       &MainWindow::onQuit);
    addAction("board-size", &MainWindow::onBoardSize);
    addAction("settings",   &MainWindow::onSettings);
    addAction("about",      &MainWindow::onAbout);
    addAction("command-palette", &MainWindow::onCommandPalette);
    addAction("analyze",    &MainWindow::onStartAnalysis);
    addAction("stop",       &MainWindow::onStopAnalysis);

    // Rule actions — use a stateful string action.
    auto ruleAction = Gio::SimpleAction::create_radio_string("set-rule", "freestyle");
    ruleAction->signal_activate().connect([this, ruleAction](const Glib::VariantBase &param) {
        auto val = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring>>(param).get();
        ruleAction->change_state(Glib::Variant<Glib::ustring>::create(val));

        if (val == "freestyle")   onSetRule(GameRule::Freestyle);
        else if (val == "standard")   onSetRule(GameRule::Standard);
        else if (val == "renju")      onSetRule(GameRule::Renju);
    });
    add_action(ruleAction);

    // UI-06: "Engine plays" side selector — a radio-string action mirroring
    // set-rule above. Replaces the old "Analysis" menu, which only duplicated
    // the toolbar's Analyze/Stop buttons. Unlike set-rule, this one DOES seed
    // its state from persisted config: syncEnginePlaysMenu() is called after
    // SettingsStorage::load() in the constructor.
    enginePlaysAction_ = Gio::SimpleAction::create_radio_string("engine-plays", "off");
    enginePlaysAction_->signal_activate().connect(
        [this](const Glib::VariantBase &param) {
            auto val = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring>>(param).get();
            enginePlaysAction_->change_state(Glib::Variant<Glib::ustring>::create(val));

            if (val == "black")      onSetEnginePlays(EnginePlaysSide::Black);
            else if (val == "white") onSetEnginePlays(EnginePlaysSide::White);
            else                     onSetEnginePlays(EnginePlaysSide::Off);
        });
    add_action(enginePlaysAction_);

    // ANLZ-01: "Analyze Mode" — a checkable (boolean) action. Seeds its state
    // from persisted ViewConfig via syncAnalyzeModeMenu(), called after
    // SettingsStorage::load() in the constructor (like engine-plays above).
    analyzeModeAction_ = Gio::SimpleAction::create_bool("analyze-mode", false);
    analyzeModeAction_->signal_change_state().connect(
        [this](const Glib::VariantBase &param) {
            bool active = Glib::VariantBase::cast_dynamic<Glib::Variant<bool>>(param).get();
            // set_state (not change_state) — change_state re-emits this very
            // signal and would recurse. syncAnalyzeModeMenu() also uses set_state.
            analyzeModeAction_->set_state(Glib::Variant<bool>::create(active));
            onToggleAnalyzeMode(active);
        });
    add_action(analyzeModeAction_);

    // PROTO-06: two checkable View-menu actions for the live search overlay.
    // Both default true; seeded from persisted ViewConfig by
    // syncSearchOverlayMenu() after SettingsStorage::load() in the constructor.
    auto makeViewToggle = [this](const char *name, void (MainWindow::*handler)(bool)) {
        auto action = Gio::SimpleAction::create_bool(name, true);
        action->signal_change_state().connect(
            [this, action, handler](const Glib::VariantBase &param) {
                bool active = Glib::VariantBase::cast_dynamic<Glib::Variant<bool>>(param).get();
                action->set_state(Glib::Variant<bool>::create(active));
                (this->*handler)(active);
            });
        add_action(action);
        return action;
    };
    searchOverlayAction_ = makeViewToggle("show-search-overlay", &MainWindow::onToggleSearchOverlay);
    searchWinrateAction_ = makeViewToggle("show-search-winrate", &MainWindow::onToggleSearchWinrate);
    analysisAction_ = makeViewToggle("show-analysis-panel", &MainWindow::onToggleAnalysisPanel);
    logAction_ = makeViewToggle("show-bottom-panel", &MainWindow::onToggleBottomPanel);
    auto logToggle = [this](const char *name, bool engine) {
        auto action = Gio::SimpleAction::create_bool(name, false);
        action->signal_change_state().connect([this, engine](const Glib::VariantBase &value) {
            setLog(engine, Glib::VariantBase::cast_dynamic<Glib::Variant<bool>>(value).get());
        });
        add_action(action);
        return action;
    };
    moveAction_ = logToggle("show-move-log", false);
    engineAction_ = logToggle("show-engine-log", true);

    const auto prefs = SettingsStorage::settingsFilePath().parent_path() / "rapfi-gui.ui";
    const bool reduced = ui_preferences::reducedMotion(prefs);
    auto motionAction = Gio::SimpleAction::create_bool("reduce-motion", reduced);
    motionAction->signal_change_state().connect(
        [this, prefs, action = motionAction.get()](const Glib::VariantBase &value) {
            action->set_state(value);
            const bool active = Glib::VariantBase::cast_dynamic<Glib::Variant<bool>>(value).get();
            setReducedMotion(active);
            ui_preferences::saveReducedMotion(prefs, active);
        });
    add_action(motionAction);
    setReducedMotion(reduced);

    // UI-21: the former menu-bar row is now a hamburger menu in the header bar
    // (same Gio::Menu model, so every "win.*" action and shortcut is unchanged).
    menuButton_.set_icon_name("ranls-menu-symbolic");
    menuButton_.set_menu_model(buildMenuModel());
    menuButton_.set_primary(true);   // F10 opens it, like a menu bar
    setButtonTooltipAndLabel(menuButton_, i18n::tr("Main menu"));
}

// I18N-02: built from the active language, so a language change rebuilds it
// (Gio::Menu items hold their label text; there is no in-place retranslate).
Glib::RefPtr<Gio::Menu> MainWindow::buildMenuModel()
{
    auto menuModel = Gio::Menu::create();

    // Game menu.
    auto gameMenu = Gio::Menu::create();
    gameMenu->append(i18n::tr("New"),        "win.new-game");
    gameMenu->append(i18n::tr("Load"),       "win.load-game");
    gameMenu->append(i18n::tr("Save"),       "win.save-game");

    auto ruleSection = Gio::Menu::create();
    ruleSection->append("Freestyle Gomoku",     "win.set-rule::freestyle");
    ruleSection->append("Standard Gomoku",      "win.set-rule::standard");
    ruleSection->append("Free Renju",           "win.set-rule::renju");

    gameMenu->append_submenu(i18n::tr("Rule"), ruleSection);
    gameMenu->append(i18n::tr("Board Size"),  "win.board-size");

    auto gameSection2 = Gio::Menu::create();
    gameSection2->append(i18n::tr("Quit"), "win.quit");
    gameMenu->append_section("", gameSection2);

    // Players menu.
    auto playersMenu = Gio::Menu::create();
    playersMenu->append(i18n::tr("Settings…"), "win.settings");

    // Engine plays menu (UI-06) — pick which side the engine auto-plays.
    auto enginePlaysMenu = Gio::Menu::create();
    enginePlaysMenu->append(i18n::tr("Black"), "win.engine-plays::black");
    enginePlaysMenu->append(i18n::tr("White"), "win.engine-plays::white");
    enginePlaysMenu->append(i18n::tr("Off"),   "win.engine-plays::off");

    // ANLZ-01: Analyze Mode checkbox lives in its own section of the same menu.
    auto analyzeModeSection = Gio::Menu::create();
    analyzeModeSection->append(i18n::tr("Analyze Mode"), "win.analyze-mode");
    enginePlaysMenu->append_section("", analyzeModeSection);

    // View menu (PROTO-06) — live search-overlay toggles.
    auto viewMenu = Gio::Menu::create();
    viewMenu->append(i18n::tr("Search Overlay"),       "win.show-search-overlay");
    viewMenu->append(i18n::tr("Search Winrate Tags"),  "win.show-search-winrate");
    viewMenu->append(i18n::tr("Analysis Panel"),       "win.show-analysis-panel");
    viewMenu->append(i18n::tr("Move Log"), "win.show-move-log");
    viewMenu->append(i18n::tr("Engine Log"), "win.show-engine-log");
    viewMenu->append(i18n::tr("Move/Engine Log Panel"), "win.show-bottom-panel");
    viewMenu->append(i18n::tr("Reduce motion"),       "win.reduce-motion");
    viewMenu->append(i18n::tr("Command Palette…"),     "win.command-palette");

    // Help menu.
    auto helpMenu = Gio::Menu::create();
    helpMenu->append(i18n::tr("About"), "win.about");

    menuModel->append_submenu(i18n::tr("Game"),         gameMenu);
    menuModel->append_submenu(i18n::tr("Players"),      playersMenu);
    menuModel->append_submenu(i18n::tr("Engine plays"), enginePlaysMenu);
    menuModel->append_submenu(i18n::tr("View"),         viewMenu);
    menuModel->append_submenu(i18n::tr("Help"), helpMenu);
    return menuModel;
}

// ─── Toolbar (header bar buttons) ────────────────────────────────────────────
// UI-21: icon-first header bar. File and navigation actions are symbolic
// icons (tooltip + accessible name each); Analyze/Stop are the one place a
// text label stays, because they are the primary actions.
void MainWindow::buildToolbar()
{
    headerBar_.set_show_title_buttons(true);

    // I18N-02: tooltips / accessible names / labels are applied by
    // retranslateToolbar() (called at the end, and again on a language change).
    auto makeIconButton = [](const char *icon) {
        auto *btn = Gtk::make_managed<Gtk::Button>();
        btn->set_icon_name(icon);
        return btn;
    };
    auto makeLabelButton = [](const char *icon, Gtk::Label *&labelOut) {
        auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        box->append(*Gtk::make_managed<Gtk::Image>(Gio::ThemedIcon::create(icon)));
        labelOut = Gtk::make_managed<Gtk::Label>();
        box->append(*labelOut);
        auto *btn = Gtk::make_managed<Gtk::Button>();
        btn->set_child(*box);
        return btn;
    };

    // ── Start: hamburger menu, then file group (linked) ─────────────────────
    headerBar_.pack_start(menuButton_);

    auto *fileGroup = &files_;
    fileGroup->add_css_class("linked");

    btnNew_  = makeIconButton("ranls-new-symbolic");
    btnLoad_ = makeIconButton("ranls-open-symbolic");
    btnSave_ = makeIconButton("ranls-save-symbolic");
    auto *btnSave = btnSave_;

    btnNew_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onNewGame));
    btnLoad_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onLoadGame));
    btnSave->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onSaveGame));

    fileGroup->append(*btnNew_);
    fileGroup->append(*btnLoad_);
    fileGroup->append(*btnSave);
    headerBar_.pack_start(*fileGroup);

    // UI-03: persistent rule indicator -- always visible in the header bar,
    // not only inside the Game > Rule menu. Kept current by updateRuleLabel().
    // UI-21: styled as a small pill ("chip") instead of bare dim text.
    ruleLabel_.add_css_class("chip");
    ruleLabel_.set_valign(Gtk::Align::CENTER);
    headerBar_.pack_start(ruleLabel_);

    // ── Center: analysis group (linked) ─────────────────────────────────────
    auto *analysisGroup = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
    analysisGroup->add_css_class("linked");

    auto *btnStart = btnStart_ = makeLabelButton("ranls-analysis-symbolic", lblStart_);
    auto *btnStop  = btnStop_  = makeLabelButton("ranls-stop-symbolic", lblStop_);
    btnStart->add_css_class("suggested-action");

    btnStart->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onStartAnalysis));
    btnStop->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onStopAnalysis));

    analysisGroup->append(*btnStart);
    analysisGroup->append(*btnStop);
    headerBar_.set_title_widget(*analysisGroup);

    // ── Right-side: navigation group (linked) ───────────────────────────────
    auto *navGroup = &navigation_;
    navGroup->add_css_class("linked");

    btnFirst_ = makeIconButton("ranls-first-symbolic");
    btnUndo_  = makeIconButton("ranls-undo-symbolic");
    btnRedo_  = makeIconButton("ranls-redo-symbolic");
    btnLast_  = makeIconButton("ranls-last-symbolic");

    btnFirst_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onUndoAll));
    btnUndo_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onUndo));
    btnRedo_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onRedo));
    btnLast_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::onRedoAll));

    navGroup->append(*btnFirst_);
    navGroup->append(*btnUndo_);
    navGroup->append(*btnRedo_);
    navGroup->append(*btnLast_);
    headerBar_.pack_end(*navGroup);

    morePopover_.set_child(moreBox_);
    more_.set_popover(morePopover_);
    more_.set_icon_name("view-more-symbolic");
    more_.set_visible(false);
    headerBar_.pack_end(more_);
    set_titlebar(headerBar_);
    retranslateToolbar();
}

void MainWindow::updateAnalysisButtons()
{
    using State = EngineController::EngineState;
    auto state = controller_.engineState();
    const bool analyzing = state == State::Analyzing;
    const bool busy = state == State::Starting || state == State::Stopping;
    lblStart_->set_text(state == State::Starting ? i18n::tr("Starting…") :
                        state == State::Stopping ? i18n::tr("Stopping…") :
                        analyzing ? i18n::tr("Analyzing…") :
                        analysisPanel_.engineStatus().paused() ? i18n::tr("Analyze again") :
                        i18n::tr("Analyze"));
    btnStart_->set_sensitive(!busy && !analyzing);
    if (analyzing) btnStart_->remove_css_class("suggested-action");
    else btnStart_->add_css_class("suggested-action");
    btnStop_->set_sensitive(analyzing || gameState_.matchConfig().enginePlays != EnginePlaysSide::Off);
}

void MainWindow::retranslateToolbar()
{
    setButtonTooltipAndLabel(menuButton_, i18n::tr("Main menu"));
    const auto &v = gameState_.viewConfig();
    auto tip = [](Gtk::Button &button, const std::string &label, const std::string &key) {
        setButtonTooltipAndLabel(button, key.empty() ? label : label + " (" + key + ")");
    };
    tip(*btnNew_, i18n::tr("New game"), v.hotkeyNewGame);
    setButtonTooltipAndLabel(more_, i18n::tr("More controls"));
    railLabel_.set_text(i18n::tr("Analysis"));
    setButtonTooltipAndLabel(rail_, i18n::tr("Analysis Panel"));
    setButtonTooltipAndLabel(dismiss_, i18n::tr("Analysis Panel"));
    setButtonTooltipAndLabel(collapse_, layout_.logs ? i18n::tr("Collapse logs") : i18n::tr("Expand logs"));
    updateLogLabels();
    setButtonTooltipAndLabel(*btnLoad_,  i18n::tr("Load game"));
    setButtonTooltipAndLabel(*btnSave_,  i18n::tr("Save game"));
    updateAnalysisButtons();
    lblStop_->set_text(i18n::tr("Stop analysis"));
    tip(*btnStart_, i18n::tr("Start analysis"), v.hotkeyAnalyze);
    tip(*btnStop_, i18n::tr("Stop analysis"), v.hotkeyStop);
    setButtonTooltipAndLabel(*btnFirst_, i18n::tr("Jump to first move"));
    tip(*btnUndo_, i18n::tr("Undo move"), v.hotkeyUndo);
    tip(*btnRedo_, i18n::tr("Redo move"), v.hotkeyRedo);
    setButtonTooltipAndLabel(*btnLast_,  i18n::tr("Jump to last move"));
}

bool MainWindow::applyLanguage(const std::string &code)
{
    // setLanguage() notifies the listener registered in the constructor, which
    // runs refreshTranslatedUi().
    return i18n::setLanguage(code);
}

void MainWindow::refreshTranslatedUi()
{
    notice_.dismiss();
    menuButton_.set_menu_model(buildMenuModel());
    retranslateToolbar();
    updateRuleLabel();
    boardView_.retranslate();
    analysisPanel_.retranslate();
    bottomPanel_.retranslate();
    healthBar_.retranslate();
    if (palette_)
        palette_->retranslate();
}

// ─── Layout ──────────────────────────────────────────────────────────────────
void MainWindow::buildLayout()
{
    caption_.set_halign(Gtk::Align::CENTER);
    caption_.set_margin_bottom(8);
    for (auto &row : captionRows_) {
        row.set_spacing(16);
        row.set_halign(Gtk::Align::CENTER);
        caption_.append(row);
    }
    for (std::size_t i = 0; i < captionParts_.size(); ++i) {
        auto &part = captionParts_[i];
        part.set_wrap(true);
        part.set_justify(Gtk::Justification::CENTER);
        if (i >= 2) part.add_css_class("caption");
        captionRows_[i < 2 ? 0 : 1].append(part);
    }
    boardColumn_.append(boardView_);
    boardColumn_.append(caption_);
    mainHPaned_.set_wide_handle(true);
    mainHPaned_.set_start_child(boardColumn_);
    mainHPaned_.set_end_child(side_);
    mainHPaned_.set_shrink_start_child(false);
    mainHPaned_.set_shrink_end_child(false);
    mainHPaned_.set_hexpand(true);
    row_.append(mainHPaned_);
    auto *railContent = Gtk::make_managed<Gtk::Overlay>();
    auto *arrow = Gtk::make_managed<Gtk::Image>();
    arrow->set_from_icon_name("go-previous-symbolic");
    arrow->set_margin_bottom(112);
    railContent->set_child(*arrow);
    railLabel_.set_halign(Gtk::Align::CENTER);
    railLabel_.set_valign(Gtk::Align::CENTER);
    railContent->add_overlay(railLabel_);
    rail_.set_child(*railContent);
    rail_.add_css_class("restore-rail");
    rail_.add_css_class("flat");
    rail_.signal_clicked().connect([this] { onToggleAnalysisPanel(true); });
    row_.append(rail_);
    rootBox_.append(healthBar_); // above the workspace, so it shows without the analysis panel
    workspace_.set_child(row_);
    workspace_.add_overlay(notice_);
    workspace_.set_vexpand(true);
    rootBox_.append(workspace_);

    dismiss_.set_icon_name("window-close-symbolic");
    dismiss_.set_halign(Gtk::Align::END);
    dismiss_.signal_clicked().connect([this] { onToggleAnalysisPanel(false); });
    side_.add_css_class("panel");
    side_.append(dismiss_);
    analysisPanel_.setTreeCollapsed(layout_.treeCollapsed);
    analysisScroll_.set_child(analysisPanel_);
    analysisScroll_.set_vexpand(true);
    analysisArea_.set_child(analysisScroll_);
    mainVPaned_.set_orientation(Gtk::Orientation::VERTICAL);
    mainVPaned_.set_wide_handle(true);
    mainVPaned_.set_start_child(analysisArea_);
    mainVPaned_.set_shrink_start_child(false);
    mainVPaned_.set_shrink_end_child(false);
    side_.append(mainVPaned_);

    bottomPanel_.signal_errors_changed.connect(sigc::mem_fun(*this, &MainWindow::updateLogLabels));
    bottomPanel_.set_show_tabs(false);
    drawer_.append(bottomPanel_);
    drawer_.add_css_class("workspace-drawer");
    moveLog_.set_action_name("win.show-move-log");
    engineLog_.set_action_name("win.show-engine-log");
    errorBadge_.add_css_class("log-errors");
    errorBadge_.set_valign(Gtk::Align::CENTER);
    appendSectionTab(logBar_, moveLog_, "ranls-history-symbolic", moveLogLabel_);
    appendSectionTab(logBar_, engineLog_, "ranls-terminal-symbolic", engineLogLabel_, &errorBadge_);
    // Both rows share the same breakpoint even when the tree is scrolled.
    logBarSize_ = Gtk::WidgetPaintable::create(logBar_);
    logBarSize_->signal_invalidate_size().connect([this] {
        const bool showText = logBar_.get_width() >= 320;
        moveLogLabel_.set_visible(showText);
        engineLogLabel_.set_visible(showText);
        analysisPanel_.setTreeTabLabelsVisible(showText);
    });
    collapse_.signal_clicked().connect([this] { onToggleBottomPanel(!layout_.logs); });
    logBar_.add_css_class("section-tabs");
    collapse_.set_hexpand(true);
    collapse_.set_halign(Gtk::Align::END);
    logBar_.append(collapse_);
    set_child(rootBox_);
    syncWorkspace();
    buildCommandPalette();

    // GTK reports clamped positions during allocation. Only remember explicit
    // divider changes, never temporary sizes while hiding or moving a child.
    auto track = [this](Gtk::Paned &pane, double &fraction, bool vertical) {
        pane.property_position().signal_changed().connect([this, &pane, &fraction, vertical] {
            if (allocating_ || !pane.get_mapped() || !pane.get_end_child()
                || !pane.get_end_child()->get_visible()) return;
            const int size = vertical ? pane.get_height() : pane.get_width();
            if (size > 0) fraction = std::clamp(double(pane.get_position()) / size, .15, .85);
        });
    };
    track(mainHPaned_, layout_.board, false);
    track(mainVPaned_, layout_.content, true);
    track(analysisPanel_.split(), layout_.upper, true);
}

void MainWindow::updateLogLabels()
{
    const int moves = gameState_.history().moveCount();
    const int errors = static_cast<int>(bottomPanel_.retainedErrors());
    const auto count = " (" + std::to_string(moves) + ")";
    moveLogLabel_.set_text(i18n::tr("Moves") + count);
    setButtonTooltipAndLabel(moveLog_, i18n::tr("Move Log") + count);
    engineLogLabel_.set_text(i18n::tr("Engine"));
    errorBadge_.set_visible(errors > 0);
    auto engineTitle = i18n::tr("Engine Log");
    if (errors) {
        errorBadge_.set_text(std::to_string(errors));
        engineTitle += " (" + i18n::format(errors == 1 ? i18n::tr("%d error") : i18n::tr("%d errors"), errors) + ")";
    }
    setButtonTooltipAndLabel(engineLog_, engineTitle);
}

void MainWindow::setReducedMotion(bool reduced)
{
    side_.setReduced(reduced);
    drawer_.setReduced(reduced);
    notice_.setReduced(reduced);
    boardView_.setReducedMotion(reduced);
    analysisPanel_.setReducedMotion(reduced);
}

void MainWindow::updateCaption()
{
    const auto &board = gameState_.board();
    const auto last = gameState_.lastMove();
    const auto side = gameState_.matchConfig().enginePlays;
    std::array<std::string, 5> facts;
    facts[0] = board.sideToMove() == Stone::Black
        ? i18n::tr("Black to move") : i18n::tr("White to move");
    facts[1] = ruleLabel_.get_text().raw();
    if (last.isValid(board.size()))
        facts[2] = i18n::format(i18n::tr("Move %d"), board.plyCount()) + " "
                 + std::string(1, char('A' + last.x)) + std::to_string(board.size() - last.y);
    if (gameState_.viewConfig().analyzeMode) facts[3] = i18n::tr("Analyze Mode");
    if (side != EnginePlaysSide::Off)
        facts[4] = i18n::tr("Engine plays") + " "
                 + (side == EnginePlaysSide::Black ? i18n::tr("Black") : i18n::tr("White"));
    for (std::size_t i = 0; i < facts.size(); ++i) {
        captionParts_[i].set_text(facts[i]);
        captionParts_[i].set_visible(!facts[i].empty());
    }
    captionRows_[1].set_visible(!(facts[2].empty() && facts[3].empty() && facts[4].empty()));
}

void MainWindow::onToggleAnalysisPanel(bool show)
{
    if (floating_) overlayOpen_ = show;
    else layout_.analysis = show;
    syncWorkspace();
    if (!show) rail_.grab_focus();
    else if (floating_) dismiss_.grab_focus();
}

void MainWindow::onToggleBottomPanel(bool show)
{
    setLog(layout_.engineLog, show);
}

void MainWindow::setLog(bool engine, bool open)
{
    // Moving the tab bar into the drawer clears GTK's current focus.
    const bool focusTab = !open || moveLog_.has_focus() || engineLog_.has_focus();
    layout_.engineLog = engine;
    layout_.logs = open;
    syncWorkspace();
    if (focusTab) (engine ? engineLog_ : moveLog_).grab_focus();
}

void MainWindow::syncWorkspace()
{
    const bool shown = floating_ ? overlayOpen_ : layout_.analysis;
    if (floating_ && side_.get_parent() != &workspace_) {
        mainHPaned_.unset_end_child();
        workspace_.add_overlay(side_);
    } else if (!floating_ && side_.get_parent() != &mainHPaned_) {
        workspace_.remove_overlay(side_);
        mainHPaned_.set_end_child(side_);
    }
    side_.reveal(shown);
    dismiss_.set_visible(floating_);
    rail_.set_visible(!shown);

    // Short windows keep the analysis allocation intact underneath the drawer.
    const bool dock = shown && !narrow_;
    auto &overlay = shown ? analysisArea_ : workspace_;
    Gtk::Widget *target = dock ? static_cast<Gtk::Widget *>(&mainVPaned_) : &overlay;
    if (drawer_.get_parent() != target) {
        if (drawer_.get_parent() == &mainVPaned_) mainVPaned_.unset_end_child();
        else if (auto *parent = dynamic_cast<Gtk::Overlay *>(drawer_.get_parent()))
            parent->remove_overlay(drawer_);
        drawer_.set_valign(dock ? Gtk::Align::FILL : Gtk::Align::END);
        drawer_.set_size_request(-1, dock ? -1 : 180);
        if (dock) mainVPaned_.set_end_child(drawer_);
        else overlay.add_overlay(drawer_);
        // UI-31: the docked drawer has the Paned divider; an overlay needs its own edge.
        if (dock) drawer_.remove_css_class("floating");
        else drawer_.add_css_class("floating");
    }
    // Floating panels are added after the notice when the window changes size.
    if (workspace_.get_last_child() != &notice_) notice_.insert_at_end(workspace_);
    const bool open = layout_.logs;
    // Keep a single tab bar above the log content, or at the foot of the
    // workspace when collapsed so either log can still be opened directly.
    Gtk::Box &host = open ? drawer_ : (shown ? side_ : rootBox_);
    if (logBar_.get_parent() != &host) {
        if (auto *parent = dynamic_cast<Gtk::Box *>(logBar_.get_parent())) parent->remove(logBar_);
        if (open) host.prepend(logBar_);
        else host.append(logBar_);
    }
    auto state = [](bool active) { return Glib::Variant<bool>::create(active); };
    analysisAction_->set_state(state(shown));
    logAction_->set_state(state(open));
    moveAction_->set_state(state(open && !layout_.engineLog));
    engineAction_->set_state(state(open && layout_.engineLog));
    collapse_.set_icon_name(open ? "pan-down-symbolic" : "pan-up-symbolic");
    setButtonTooltipAndLabel(collapse_, open ? i18n::tr("Collapse logs") : i18n::tr("Expand logs"));
    bottomPanel_.set_current_page(layout_.engineLog ? 1 : 0);
    drawer_.reveal(open);
    queue_resize();
}

void MainWindow::adaptHeader(int width)
{
    auto minimum = [](Gtk::Widget &widget) {
        int min, natural, a, b;
        widget.measure(Gtk::Orientation::HORIZONTAL, -1, min, natural, a, b);
        return min;
    };
    const int required = minimum(files_) + minimum(navigation_)
        + minimum(*headerBar_.get_title_widget()) + minimum(menuButton_) + 360;
    const bool compact = width < std::max(1000, required);
    if (compact == compact_) return;
    compact_ = compact;
    morePopover_.popdown();
    if (compact) {
        headerBar_.remove(files_);
        headerBar_.remove(navigation_);
        moreBox_.append(files_);
        moreBox_.append(navigation_);
    } else {
        moreBox_.remove(files_);
        moreBox_.remove(navigation_);
        headerBar_.pack_start(files_);
        headerBar_.pack_end(navigation_);
    }
    ruleLabel_.set_visible(!compact);
    more_.set_visible(compact);
}

void MainWindow::restoreSplits()
{
    auto restore = [](Gtk::Paned &pane, int size, double fraction) {
        if (!pane.get_mapped() || !pane.get_end_child() || !pane.get_end_child()->get_visible()) return;
        const int low = pane.property_min_position(), high = pane.property_max_position();
        if (high >= low) pane.set_position(std::clamp(int(size * fraction), low, high));
    };
    restore(mainHPaned_, mainHPaned_.get_width(),
            boardFraction(workspaceSize(get_width(), get_height()), layout_.board));
    if (layout_.logs) restore(mainVPaned_, mainVPaned_.get_height(), layout_.content);
    auto &split = analysisPanel_.split();
    if (!narrow_) restore(split, split.get_height(), layout_.upper);
}

void MainWindow::size_allocate_vfunc(int width, int height, int baseline)
{
    allocating_ = true;
    adaptHeader(width);
    const auto mode = workspaceSize(width, height);
    const bool narrow = mode == WorkspaceSize::Narrow;
    analysisPanel_.setLayout(narrow, mode == WorkspaceSize::Wide);
    int minimum, natural, a, b;
    analysisPanel_.measure(Gtk::Orientation::HORIZONTAL, -1, minimum, natural, a, b);
    const bool floating = width < minimum + 260;
    if (narrow != narrow_ || floating != floating_) {
        narrow_ = narrow;
        floating_ = floating;
        overlayOpen_ = false;
        syncWorkspace();
    }
    Gtk::ApplicationWindow::size_allocate_vfunc(width, height, baseline);
    restoreSplits();
    allocating_ = false;
}

// ─── Signal wiring ───────────────────────────────────────────────────────────
void MainWindow::connectSignals()
{
    // ARCH-02: the coordinator's ENG-02 revert changed enginePlays in GameState
    // only (never persisted) — re-sync the menu radio.
    coordinator_.signal_engine_plays_reverted.connect([this]() { syncEnginePlaysMenu(); });

    // Board click → place a move.
    boardView_.signal_move_clicked.connect([this](Coord pos) {
        // ANLZ-05: a click during an in-flight analysis places the stone. Stop
        // the search first — stopAnalysis() clears GameState::analyzing_ and
        // returns the controller to Idle synchronously, so makeMove()'s
        // `if (analyzing_) return false;` guard (deliberately unchanged) passes.
        // The signal_board_changed it emits re-enters scheduleAnalyzeModeRestart()
        // for the new position. Gate on isAnalyzing() so a click with no engine /
        // no search stays a plain makeMove().
        if (controller_.isAnalyzing())
            controller_.stopAnalysis();
        gameState_.makeMove(pos);
    });

    // Board state changed → refresh view.
    gameState_.signal_board_changed.connect([this]() {
        boardView_.setCandidates(gameState_.pvLines());
        if (analysisPanel_.engineStatus().paused()) {
            analysisPanel_.engineStatus().positionChanged();
            updateAnalysisButtons();
        }
        // Clear the hover preview overlay when a new move is placed (not tied to
        // state_.pvLines(), so update() below can't refresh it on its own).
        // The engine overlays are intentionally NOT cleared here: GameState
        // clears pvLines_ (STATE-01) and the PROTO-06 search overlay
        // (resetAnalysisState) itself on every position change, so update()
        // below repopulates from correct, post-change state — a separate clear
        // here was redundant defensive code.
        boardViewModel_.pvPreview.clear();

        boardViewModel_.update();
        boardView_.queueRedraw();

        // Refresh database for the new position if enabled.
        if (gameState_.viewConfig().showDatabase) {
            controller_.queryDatabase();
        }

        updateCaption();
        // Update move log.
        auto &hist = gameState_.history();
        Glib::ustring log;
        int count = hist.moveCount();
        for (int i = 0; i < count; ++i) {
            Coord c = hist.moves()[i];
            if (i % 2 == 0)
                log += Glib::ustring::compose("%1. ", (i / 2) + 1);
            log += Glib::ustring::compose("%1%2 ",
                       std::string(1, static_cast<char>('A' + c.x)),
                       std::to_string(gameState_.boardSize() - c.y));
        }
        bottomPanel_.clear();
        bottomPanel_.appendMoveLog(log);
        updateLogLabels();

        // UI-06: a position change may hand the turn to the side the engine
        // plays — check if an auto-move is now due.
        maybeStartAutoMove();

        // ANLZ-01: a position change means the current analysis (if any) is now
        // stale — restart it on the new position so the WinGraph gains a point.
        // ANLZ-07: force=true — this is a genuine position change, so any
        // cached "converged" result (necessarily for a DIFFERENT position)
        // must never suppress analysing this one.
        scheduleAnalyzeModeRestart(/*force=*/true);
    });

    // UI-03: rule changed → refresh the persistent rule indicator and
    // re-derive board-view state that depends on the rule (Renju forbidden
    // points -- see BoardViewModel::update()/RenjuRule::forbiddenPoints()).
    // Previously nothing listened to this signal at all.
    gameState_.signal_rule_changed.connect([this]() {
        updateRuleLabel();
        boardViewModel_.update();
        boardView_.queueRedraw();
    });

    // Move selected → jump and redraw.
    gameState_.signal_move_selected.connect([this](int /*moveIndex*/) {
        boardViewModel_.update();
        boardView_.queueRedraw();
    });

    // PV hover → show ghost stones.
    analysisPanel_.pvView().signal_pv_hovered.connect(
        [this](std::vector<Coord> pvMoves) {
            boardViewModel_.pvPreview = pvMoves;
            boardView_.queueRedraw();
        });

    analysisPanel_.pvView().signal_pv_hover_left.connect([this]() {
        boardViewModel_.pvPreview.clear();
        boardView_.queueRedraw();
    });

    // Engine analysis updated → refresh board-derived render state in realtime.
    gameState_.signal_engine_analysis.connect([this]() {
        boardView_.setCandidates(gameState_.pvLines());
        boardViewModel_.update();
        boardView_.queueRedraw();
    });

    // PROTO-06: the live per-cell search overlay updates on its own coalesced
    // channel (GameState::signal_analysis_overlay — driven by the same RT-01
    // tick, plus flush()/clearAnalysisOverlay() from EngineController).
    gameState_.signal_analysis_overlay.connect([this]() {
        boardViewModel_.update();
        boardView_.queueRedraw();
    });

    // Database updates.
    controller_.signal_database_entry.connect([this](const DatabaseEntry& entry) {
        gameState_.addDatabaseEntry(entry);
    });

    controller_.signal_database_refresh.connect([this]() {
        gameState_.clearDatabase();
    });

    controller_.signal_database_done.connect([this]() {
        gameState_.updateDatabase();
    });

    gameState_.signal_database_updated.connect([this]() {
        boardViewModel_.update();
        boardView_.queueRedraw();
    });

    // Engine output → Engine Log tab as [RECV].
    controller_.signal_engine_output.connect([this](std::string type, std::string line) {
        bottomPanel_.appendRecv(type, line);
    });

    // PROTO-03: a matched `.ptc` on_reply fired a whitelisted sink. Three
    // destinations, all reusing existing UI surfaces (no BoardRenderer /
    // BoardViewModel touched).
    controller_.signal_custom_action.connect([this](const protoext::SinkAction &a) {
        if (a.sink == "set_status_field" && a.args.size() == 2) {
            analysisPanel_.engineStatus().setStatusField(a.args[0], a.args[1]);
        } else if (a.sink == "toast" && a.args.size() == 1) {
            notice_.post(a.args[0]);
            // The notice expires and may be truncated. Keep the full text.
            bottomPanel_.appendRecv("Message", a.args[0]);
        } else if (a.sink == "log" && a.args.size() == 1) {
            bottomPanel_.appendRecv("Output", a.args[0]);
        }
    });

    // All commands sent to engine → Engine Log tab as [SEND].
    controller_.signal_line_sent.connect([this](const std::string &cmd) {
        bottomPanel_.appendSend(cmd);
    });

    // User-typed command from BottomPanel → engine.
    bottomPanel_.signal_command_sent.connect([this](std::string cmd) {
        if (!commandDispatcher_) return;
        bool handled = commandDispatcher_->executeLine(cmd);
        (void)handled;
    });

    // Engine state changes → update indicator.
    controller_.signal_state_changed.connect([this](EngineController::EngineState state) {
        auto &strip = analysisPanel_.engineStatus();
        if (state == EngineController::EngineState::Starting)
            analysisPanel_.hideEngineCrashBanner();
        strip.setEngineState(state);
        if (strip.disconnected())
            analysisPanel_.showInfoBanner(i18n::tr("Failed to start engine") + std::string(": ") +
                                          gameState_.engineConfig().enginePath);
        updateAnalysisButtons();
    });

    // Config changes → update view and theme.
    gameState_.signal_config_changed.connect([this]() {
        // UX-06: theme (System/Light/Dark) — driven through GTK Settings
        // (no libadwaita in this build). System leaves the GTK default alone.
        theme::apply(gameState_.viewConfig().theme);
        retranslateToolbar();
        updateCaption();

        // Apply board view changes (Move numbers, Coordinates). The renderer
        // reads vm_.viewConfig.showCoordinates; refreshing the model here and
        // queuing a redraw is what makes the Settings toggle take effect.
        boardViewModel_.update();
        boardView_.queueRedraw();

        // ENG-02: keep the "Engine plays" radio in sync with MatchConfig for
        // changes that don't route through the menu-activate handler — e.g. the
        // dispatcher `analyze` / `!play` revert-on-engine's-turn path. This is a
        // state-only update (Gio::SimpleAction::change_state); it does NOT fire
        // signal_activate, so onSetEnginePlays does not re-enter / re-persist.
        syncEnginePlaysMenu();

        // ANLZ-01: keep the Analyze Mode checkbox / button in sync with
        // ViewConfig for any change that didn't route through onToggleAnalyzeMode
        // (state-only, no re-persist — same rationale as syncEnginePlaysMenu).
        syncAnalyzeModeMenu();

        // PROTO-06: same state-only sync for the View-menu overlay toggles.
        syncSearchOverlayMenu();
    });

    // Analysis state changes → toggle UI interaction.
    controller_.signal_state_changed.connect([this](EngineController::EngineState state) {
        bool sensitive = (state != EngineController::EngineState::Analyzing);
        if (btnFirst_) btnFirst_->set_sensitive(sensitive);
        if (btnUndo_)  btnUndo_ ->set_sensitive(sensitive);
        if (btnRedo_)  btnRedo_ ->set_sensitive(sensitive);
        if (btnLast_)  btnLast_ ->set_sensitive(sensitive);
        if (btnNew_)   btnNew_  ->set_sensitive(sensitive);
        if (btnLoad_)  btnLoad_ ->set_sensitive(sensitive);

        // Also disable corresponding Menu items
        auto toggleAction = [this, sensitive](const char *name) {
            auto act = lookup_action(name);
            if (act) {
                auto simpleAct = std::dynamic_pointer_cast<Gio::SimpleAction>(act);
                if (simpleAct) simpleAct->set_enabled(sensitive);
            }
        };
        toggleAction("new-game");
        toggleAction("load-game");
        toggleAction("board-size");
        toggleAction("set-rule");
    });

    // Engine made a move → auto-play on the board.
    controller_.signal_engine_move.connect([this](Coord pos) {
        gameState_.makeMove(pos);
    });

    // UI-06: when the engine transitions to Idle (just started, or a search
    // finished) it may already be its turn under "Engine plays <side>".
    controller_.signal_state_changed.connect([this](EngineController::EngineState state) {
        if (state == EngineController::EngineState::Idle) {
            // PROTO-03: engine just started/reloaded — (re)register whatever
            // `.ptc` extension commands the controller now exposes (Q7).
            if (commandDispatcher_) commandDispatcher_->syncExtensionCommands();
            maybeStartAutoMove();
            // ANLZ-01: engine just became Idle (started, or a one-shot / prior
            // analyze-mode search finished) — resume pondering the current
            // position if Analyze Mode is on.
            scheduleAnalyzeModeRestart();
        }
    });

    // ENG-08: the engine is late to answer, or no longer is.
    controller_.signal_health_changed.connect([this] {
        healthBar_.sync();
        // The question is obsolete once its request is.
        if (forcePrompt_ && controller_.health().id != forcePromptRequest_) forcePrompt_.reset();
    });
    healthBar_.signal_reload.connect(sigc::mem_fun(*this, &MainWindow::onReloadStuckEngine));
    healthBar_.signal_force_stop.connect(sigc::mem_fun(*this, &MainWindow::onForceStop));
    healthBar_.signal_focus_released.connect([this] { boardView_.grab_focus(); });

    // Start/Stop/Reload buttons in EngineStatusView.
    analysisPanel_.engineStatus().signal_settings.connect([this] { onSettings(); });
    analysisPanel_.engineStatus().signal_start.connect([this]() {
        auto &cfg = gameState_.engineConfig();
        if (!cfg.enginePath.empty()) {
            controller_.startEngine();
            controller_.sendConfig();
        } else {
            onSettings();  // Open settings if no engine path.
        }
    });
    analysisPanel_.engineStatus().signal_stop.connect([this]() {
        // ENG-02: the analysis-panel Stop is the same manual intervention as
        // the toolbar Stop — cancel any armed auto-play (no-op if none).
        revertEnginePlaysToOff();
        controller_.stopEngine();
    });
    analysisPanel_.engineStatus().signal_reload.connect([this]() {
        controller_.reloadEngine();
    });

    // ANLZ-01: analysis-panel "∞" toggle — same handler as the menu checkbox.
    analysisPanel_.engineStatus().signal_analyze_mode_toggled.connect(
        [this](bool active) { onToggleAnalyzeMode(active); });

    // ENG-03: WM close button ("X") / titlebar close. Without this,
    // signal_close_request is unhandled, GTK's default close runs, main()
    // returns, and the heap-allocated MainWindow (application.cpp) is never
    // deleted — ~MainWindow/~EngineController/~EngineProcess never run, so
    // the engine subprocess never gets END or force_exit(). Route through
    // the same graceful shutdown as menu-Quit instead: veto this close,
    // start the async stop, and let its completion callback re-issue
    // close() (which re-triggers this handler — closeReady_ makes that
    // second pass fall through to GTK's real close).
    signal_close_request().connect([this]() -> bool {
        if (!closeInFlight_ && get_mapped()) {
            layout_.maximized = is_maximized();
            layout_.treeCollapsed = analysisPanel_.treeCollapsed();
            get_default_size(layout_.width, layout_.height);
            ui_preferences::saveLayout(SettingsStorage::settingsFilePath().parent_path() / "rapfi-gui.ui",
                                       layout_);
        }
        if (closeReady_) return false; // the engine is gone: let GTK close now.
        // ENG-06: closing early would kill an engine that may still be saving.
        if (!std::exchange(closeInFlight_, true)) requestGracefulClose();
        // ENG-10: with no engine to wait for, the stop has completed by now, but
        // GTK ignored its close() because this request is still being handled.
        // Otherwise veto; the stopEngine() completion re-issues the close.
        return !closeReady_;
    }, false);
}

// ── Actions ──────────────────────────────────────────────────────────────────

// UX-03: New Game and board-size Apply both discard the current board,
// move history, and variation tree with no confirmation. Guard both behind
// this helper -- but only when there is actually something to lose (an
// empty board doesn't need a nag prompt). The dialog is fire-and-forget:
// `onConfirmed` runs from the response handler, and the dialog deletes
// itself when it closes.
void MainWindow::confirmDiscardGame(const Glib::ustring &action, std::function<void()> onConfirmed)
{
    if (gameState_.history().moveCount() == 0) {
        // Board already empty -- nothing to lose, don't nag.
        onConfirmed();
        return;
    }

    auto *dialog = makeDiscardConfirmDialog(*this, action);
    dialog->signal_response().connect([dialog, onConfirmed](int response) {
        if (response == static_cast<int>(Gtk::ResponseType::YES)) {
            onConfirmed();
        }
        delete dialog;
    });
    dialog->set_visible(true);
}

void MainWindow::onNewGame()
{
    confirmDiscardGame(i18n::tr("Starting a new game"), [this]() {
        // STATE-04: keep the current (persisted) board size as the new-game
        // size rather than snapping back to DEFAULT_BOARD_SIZE. Still resync
        // the engine unconditionally -- the protocol may have last seen a
        // different size (PROTO-02), same as every other newGame() call site.
        gameState_.newGame(gameState_.boardSize());
        controller_.sendConfig();
    });
}

// IO-01: reuse the app's existing destructive-action / error-surfacing
// conventions -- a heap MessageDialog that deletes itself on response, same
// shape as confirmDiscardGame() above and the UX-02 validation feedback.
void MainWindow::showErrorDialog(const Glib::ustring &primary, const Glib::ustring &detail)
{
    auto *dialog = new Gtk::MessageDialog(*this, primary, /*use_markup=*/false,
                                          Gtk::MessageType::ERROR,
                                          Gtk::ButtonsType::OK, /*modal=*/true);
    dialog->add_css_class("workspace-dialog");
    if (!detail.empty()) dialog->set_secondary_text(detail);
    dialog->signal_response().connect([dialog](int) { delete dialog; });
    dialog->set_visible(true);
}

// RDB-02: Load Game. If the current game is non-empty, route through the same
// discard confirmation New Game uses. Inside the confirmed callback: pick a
// file, choose a reader by extension (`.rdb` -> RdbArchive, `.yxgame` ->
// legacy YxgameReader), decode it to a GameGraph and apply that to the model
// via rdb::applyGameGraphToState (newGame -> setRule -> rebuild the full
// variation tree -> replay mainline), then sendConfig() to resync the engine.
// Any parse/apply failure shows a visible error and leaves the current game
// untouched.
void MainWindow::onLoadGame()
{
    // Analyze Mode / an in-flight search would make newGame()/makeMove()
    // early-return; stop it first (mirrors onStopAnalysis()'s manual-stop).
    if (gameState_.isAnalyzing())
        onStopAnalysis();

    confirmDiscardGame(i18n::tr("Loading a game"), [this]() {
        auto dialog = Gtk::FileDialog::create();
        dialog->set_title(i18n::tr("Load Game"));

        auto rdbFilter = Gtk::FileFilter::create();
        rdbFilter->set_name(i18n::tr("RANLS game (*.rdb)"));
        rdbFilter->add_pattern("*.rdb");
        auto yxFilter = Gtk::FileFilter::create();
        yxFilter->set_name(i18n::tr("Legacy game (*.yxgame)"));
        yxFilter->add_pattern("*.yxgame");
        auto allFilter = Gtk::FileFilter::create();
        allFilter->set_name(i18n::tr("All files"));
        allFilter->add_pattern("*");
        auto filters = Gio::ListStore<Gtk::FileFilter>::create();
        filters->append(rdbFilter);
        filters->append(yxFilter);
        filters->append(allFilter);
        dialog->set_filters(filters);
        dialog->set_default_filter(rdbFilter);

        dialog->open(*this, [this, dialog](Glib::RefPtr<Gio::AsyncResult> &result) {
            std::string path;
            try {
                auto file = dialog->open_finish(result);
                if (!file) return;
                path = file->get_path();
            } catch (const Glib::Error &) {
                return; // user cancelled
            }

            const auto res = GameFileService::load(gameState_, path);
            if (!res.ok) {
                showErrorDialog(i18n::tr("Could not load game"), res.error);
                return;
            }
            controller_.sendConfig();
            notice_.post(i18n::tr("Game loaded"));
        });
    });
}

// RDB-02: Save Game. Serialises the whole variation tree (not just the played
// line) to a user-chosen `.rdb` path via rdb::toGameGraph + an RdbArchive
// writer. A write failure — or a non-`.rdb` target, for which there is no
// writer — shows a visible error dialog.
void MainWindow::onSaveGame()
{
    auto dialog = Gtk::FileDialog::create();
    dialog->set_title(i18n::tr("Save Game"));
    dialog->set_initial_name("game.rdb");

    auto rdbFilter = Gtk::FileFilter::create();
    rdbFilter->set_name(i18n::tr("RANLS game (*.rdb)"));
    rdbFilter->add_pattern("*.rdb");
    auto filters = Gio::ListStore<Gtk::FileFilter>::create();
    filters->append(rdbFilter);
    dialog->set_filters(filters);
    dialog->set_default_filter(rdbFilter);

    dialog->save(*this, [this, dialog](Glib::RefPtr<Gio::AsyncResult> &result) {
        std::string path;
        try {
            auto file = dialog->save_finish(result);
            if (!file) return;
            path = file->get_path();
        } catch (const Glib::Error &) {
            return; // user cancelled
        }

        // ARCH-05: default extension, writer lookup, meta and write all live
        // in GameFileService; this callback only surfaces the error.
        const auto res = GameFileService::save(gameState_, path, kAppDisplayName);
        if (!res.ok)
            showErrorDialog(i18n::tr("Could not save game"), res.error);
        else
            notice_.post(i18n::tr("Game saved"));
    });
}

void MainWindow::onQuit()
{
    requestGracefulClose();
}

void MainWindow::requestGracefulClose()
{
    // ENG-01: stopEngine() is now asynchronous. Closing the window
    // immediately (as before) could destroy EngineController/EngineProcess
    // mid-shutdown, dangling the pending async completion. Wait for the
    // (non-blocking) stop to actually finish — or complete synchronously if
    // there was nothing to stop — before closing. In that last case close()
    // does nothing if GTK is still handling a close request, so the
    // signal_close_request handler has to let that request through (ENG-10).
    //
    // ENG-03: shared by both the menu-Quit action and the signal_close_request
    // handler (WM "X" / titlebar close). The callback calls close(), never
    // onStopAnalysis() — a normal shutdown must not trip ENG-02's
    // auto-play-interrupt-reverts-to-manual behavior. If a shutdown is
    // already in flight (menu-Quit, or a prior close-request pass),
    // stopEngine() chains this completion onto it instead of firing early
    // (EngineController::stopEngine, state_ == Stopping) — so calling this
    // twice is safe and never double-sends END.
    controller_.stopEngine([this]() {
        controller_.stopEngine(); // ENG-08: forget a reload asked for meanwhile
        closeReady_ = true;
        close();
    });
}

void MainWindow::onReloadStuckEngine(uint64_t request)
{
    const auto health = controller_.health();
    if (health.overdue() && health.id == request) controller_.reloadEngine();
}

void MainWindow::onForceStop(uint64_t request)
{
    const auto health = controller_.health();
    if (!health.overdue() || health.id != request || forcePrompt_) return;
    if (!health.databaseRisk) return forceStop(request);
    forcePromptRequest_ = request;
    forcePrompt_.reset(makeForceStopDialog(*this));
    forcePrompt_->signal_response().connect([this, request](int response) {
        // Delete it after this handler. Stopping the engine must not find it.
        std::shared_ptr<Gtk::MessageDialog> done = std::move(forcePrompt_);
        if (!done) return;
        done->set_visible(false);
        Glib::signal_idle().connect_once([done] {});
        if (response == static_cast<int>(Gtk::ResponseType::YES)) forceStop(request);
    });
    forcePrompt_->set_visible(true);
}

void MainWindow::forceStop(uint64_t request)
{
    // ENG-02: like the other Stop buttons, this cancels an armed auto-play.
    if (controller_.forceStop(request)) revertEnginePlaysToOff();
}

void MainWindow::onSetRule(GameRule rule)
{
    gameState_.setRule(rule);
    controller_.sendConfig();
    persistGameSetup();
}

// STATE-04: write the current rule + board size to the settings file. Every
// SettingsStorage::save() call must pass the *current* value of all four
// config blocks (STATE-02 hazard: save() truncates and rewrites the whole
// file, so a default-constructed block wipes the others).
void MainWindow::persistGameSetup()
{
    SettingsStorage::save(gameState_.engineConfig(), gameState_.viewConfig(),
                          gameState_.matchConfig(),
                          {gameState_.rule(), gameState_.boardSize()});
}

// UI-03: keeps the persistent header-bar rule indicator in sync with
// gameState_.rule(). Connected to gameState_.signal_rule_changed in
// connectSignals() and called once at startup in the constructor.
void MainWindow::updateRuleLabel()
{
    // Rule names are do-not-translate terms; only the "Rule: %s" frame is.
    const char *name = "Freestyle Gomoku";
    switch (gameState_.rule()) {
        case GameRule::Freestyle: name = "Freestyle Gomoku"; break;
        case GameRule::Standard:  name = "Standard Gomoku";  break;
        case GameRule::Renju:     name = "Free Renju";       break;
    }
    ruleLabel_.set_text(i18n::format(i18n::tr("Rule: %s"), name));
    updateCaption();
}

void MainWindow::onBoardSize()
{
    // CLEAN-01: dialog is heap-allocated (not Gtk::make_managed — it has no
    // parent container to own it) and previously never freed. hide_on_close
    // guarantees close()/user-close always route through hide(), so
    // signal_hide() is the one place to reclaim it — mirrors the common
    // gtkmm "delete self on response/hide" idiom for standalone dialogs.
    auto *dialog = new Gtk::Window();
    dialog->set_title(i18n::tr("Board Size"));
    dialog->set_transient_for(*this);
    dialog->set_modal(true);
    dialog->add_css_class("workspace-dialog");
    dialog->set_default_size(300, -1);
    dialog->set_hide_on_close(true);
    dialog->signal_hide().connect([dialog]() { delete dialog; });

    auto *box  = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
    box->set_margin(16);
    auto *spin = Gtk::make_managed<Gtk::SpinButton>(
        Gtk::Adjustment::create(gameState_.boardSize(), 5, 22, 1));
    auto *btn  = Gtk::make_managed<Gtk::Button>(i18n::tr("Apply"));

    btn->add_css_class("suggested-action");
    btn->signal_clicked().connect([this, spin, dialog]() {
        int size = static_cast<int>(spin->get_value());
        // UX-03: changing the board size discards the game as a side effect
        // of what the user framed as a *setting* change, not "start a new
        // game" -- worse than the New Game case, so it gets the same guard.
        confirmDiscardGame(i18n::tr("Changing the board size"), [this, size]() {
            gameState_.newGame(size);
            controller_.sendConfig();
            // STATE-04: persist the new size as the new-game default. Inside
            // the confirm-success callback so a cancelled confirm saves
            // nothing, and after newGame() so boardSize() reflects the change.
            persistGameSetup();
        });
        dialog->close();
    });

    auto *label = Gtk::make_managed<Gtk::Label>(i18n::tr("Board Size (5–22):"));
    label->set_halign(Gtk::Align::START);
    label->set_mnemonic_widget(*spin);
    label->add_css_class("field-heading");
    box->append(*label);
    box->append(*spin);
    auto *actions = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    actions->set_halign(Gtk::Align::END);
    auto *cancel = Gtk::make_managed<Gtk::Button>(i18n::tr("Cancel"));
    cancel->signal_clicked().connect([dialog]() { dialog->close(); });
    actions->append(*cancel);
    actions->append(*btn);
    box->append(*actions);
    dialog->set_child(*box);
    dialog->set_visible(true);
}

void MainWindow::onSettings()
{
    openSettings({});
}

void MainWindow::openSettings(const std::string &focusSettingId)
{
    // CLEAN-01: see onBoardSize() above — same delete-on-hide pattern. A
    // fresh dialog is still constructed on every open (so it always reflects
    // the current EngineConfig/ViewConfig, unlike a reused-instance approach
    // that would show stale values from the first open), just no longer leaked.
    auto *dialog = new SettingsDialog(*this, gameState_.engineConfig(), gameState_.viewConfig());
    dialog->set_hide_on_close(true);
    dialog->signal_hide().connect([dialog]() { delete dialog; });
    dialog->signal_applied.connect([this](EngineConfig eConfig, ViewConfig vConfig) {
        bool pathChanged = (eConfig.enginePath != gameState_.engineConfig().enginePath);
        gameState_.setEngineConfig(eConfig);
        gameState_.setViewConfig(vConfig);
        // Preserve the UI-06 MatchConfig block and the STATE-04 GameSetupConfig
        // block — the Settings dialog owns neither, so pass their current values
        // through rather than letting save()'s default arguments reset
        // engine_plays / rule / board_size (STATE-02 hazard).
        // I18N-03: switch the UI language live (listeners re-text the window).
        language_setting::applySetting(vConfig.language);
        SettingsStorage::save(eConfig, vConfig, gameState_.matchConfig(),
                              {gameState_.rule(), gameState_.boardSize()});

        if (pathChanged && !eConfig.enginePath.empty()) {
            // ENG-01: stopEngine() completes asynchronously now, so a
            // stopEngine(); startEngine(); pair back-to-back would have
            // startEngine() see state Stopping and no-op. reloadEngine()
            // already sequences stop -> start -> sendConfig() (only once
            // the stop has actually finished) via a completion callback.
            controller_.reloadEngine();
        } else {
            controller_.sendConfig();
        }
    });
    dialog->set_visible(true);
    if (!focusSettingId.empty())
        dialog->showSetting(focusSettingId);  // PAL-03: jump to the setting's tab + focus its control
}

// ─── PAL-02: Ctrl+K command palette ──────────────────────────────────────────
void MainWindow::buildCommandPalette()
{
    std::string lexicon;
    try {
        auto bytes = Gio::Resource::lookup_data_global("/org/ranls/palette_lexicon.tsv");
        gsize size = 0;
        const char *data = static_cast<const char *>(bytes->get_data(size));
        if (data)
            lexicon.assign(data, size);
    } catch (const Glib::Error &e) {
        // Not bundled (e.g. a test binary): the palette still works, just with
        // no synonym/stopword vocabulary.
        g_warning("palette lexicon unavailable: %s", e.what());
    }
    palette_ = std::make_unique<CommandPalette>(rootBox_, lexicon);
    palette_->setItemsProvider([this]() { return paletteItems(); });
    palette_->setRecentProvider([this]() { return gameState_.viewConfig().paletteRecent; });
    palette_->signal_item_run.connect([this](const std::string &id) {
        ViewConfig v = gameState_.viewConfig();
        palette_recent::touch(v.paletteRecent, id);
        gameState_.setViewConfig(v);
        persistGameSetup();
    });
}

void MainWindow::onCommandPalette()
{
    if (!palette_)
        return;
    if (palette_->isOpen())
        palette_->close();
    else
        palette_->open();
}

std::vector<PaletteItem> MainWindow::paletteItems()
{
    const auto specs = commandDispatcher_->commandSpecs();
    const ViewConfig &v = gameState_.viewConfig();
    auto act = [this](const char *name) { return [this, name]() { activate_action(name); }; };
    auto str = [this](const char *name, const char *value) {
        return [this, name, value]() { activate_action(name, Glib::Variant<Glib::ustring>::create(value)); };
    };
    struct Hook {
        std::function<void()> run;
        std::string           shortcut;
    };
    const std::unordered_map<std::string, Hook> actions = {
        {"act.new-game",  {[this]() { onNewGame(); }, v.hotkeyNewGame}},
        {"act.load-game", {[this]() { onLoadGame(); }, ""}},
        {"act.save-game", {[this]() { onSaveGame(); }, ""}},
        {"act.quit",      {[this]() { onQuit(); }, ""}},
        {"act.board-size", {[this]() { onBoardSize(); }, ""}},
        {"act.settings",  {[this]() { onSettings(); }, ""}},
        {"act.about",     {[this]() { onAbout(); }, ""}},
        {"act.analyze",   {[this]() { onStartAnalysis(); }, v.hotkeyAnalyze}},
        {"act.stop",      {[this]() { onStopAnalysis(); }, v.hotkeyStop}},
        {"act.analyze-mode", {act("win.analyze-mode"), ""}},
        {"act.rule-freestyle", {str("win.set-rule", "freestyle"), ""}},
        {"act.rule-standard",  {str("win.set-rule", "standard"), ""}},
        {"act.rule-renju",     {str("win.set-rule", "renju"), ""}},
        {"act.engine-plays-black", {str("win.engine-plays", "black"), ""}},
        {"act.engine-plays-white", {str("win.engine-plays", "white"), ""}},
        {"act.engine-plays-off",   {str("win.engine-plays", "off"), ""}},
        {"act.view-search-overlay", {act("win.show-search-overlay"), ""}},
        {"act.view-search-winrate", {act("win.show-search-winrate"), ""}},
        {"act.analysis-panel", {act("win.show-analysis-panel"), ""}},
        {"act.move-log", {act("win.show-move-log"), ""}},
        {"act.engine-log", {act("win.show-engine-log"), ""}},
        {"act.nav-first", {[this]() { onUndoAll(); }, ""}},
        {"act.nav-undo",  {[this]() { onUndo(); }, v.hotkeyUndo}},
        {"act.nav-redo",  {[this]() { onRedo(); }, v.hotkeyRedo}},
        {"act.nav-last",  {[this]() { onRedoAll(); }, ""}},
    };

    std::vector<PaletteItem> items;
    for (auto &entry : palette_catalog::buildEntries(specs)) {
        PaletteItem item;
        if (entry.kind == "act") {
            const auto it = actions.find(entry.id);
            if (it == actions.end())
                continue;  // metadata without a handler: never offer a dead row
            item.run      = it->second.run;
            item.shortcut = it->second.shortcut;
        } else if (entry.kind == "set") {
            const std::string id = entry.id;
            item.run = [this, id]() { openSettings(id); };
        } else {  // cmd
            const std::string name = entry.id.substr(4);
            const auto spec = std::find_if(specs.begin(), specs.end(),
                                           [&](const CommandSpec &s) { return s.name == name; });
            const bool args = spec != specs.end() && palette_catalog::commandTakesArguments(*spec);
            item.run = [this, name, args]() {
                setLog(true, true);
                if (args) {
                    bottomPanel_.focusCommandEntry("!" + name + " ");
                } else {
                    bottomPanel_.showEngineLog();
                    commandDispatcher_->executeLine("!" + name);
                }
            };
            item.shortcut = args ? "…" : "";
        }
        item.entry = std::move(entry);
        items.push_back(std::move(item));
    }
    return items;
}

void MainWindow::onAbout()
{
    // UI-11: custom AboutDialog (src/ui/about_dialog.*) replaces the stock
    // Gtk::AboutDialog. This method just owns the CLEAN-01 lifetime: see
    // onBoardSize() above — same heap + delete-on-hide pattern.
    auto *dialog = new AboutDialog(*this);
    dialog->set_hide_on_close(true);
    dialog->signal_hide().connect([dialog]() { delete dialog; });
    dialog->set_visible(true);
}

void MainWindow::onStartAnalysis()
{
    // ENG-02: asking the engine to analyze while it is its own assigned turn is
    // a manual override of auto-play — quietly cancel the arrangement. Computed
    // from the board side-to-move (available regardless of engine state) so
    // both the "engine not running" and "already running" branches below
    // revert consistently.
    coordinator_.revertEnginePlaysIfEnginesTurn();

    if (!controller_.isRunning()) {
        // Engine not running — start it first, but do NOT analyze yet.
        auto &cfg = gameState_.engineConfig();
        if (cfg.enginePath.empty()) {
            // ENG-01: reuse the same "open Settings" fallback used by
            // EngineStatusView's own Start button (see signal_start handler
            // above) instead of doing nothing silently.
            onSettings();
            return;
        }
        controller_.startEngine();
        controller_.sendConfig();
        controller_.analyze();
        return;
    }
    controller_.analyze();
}

void MainWindow::onStopAnalysis()
{
    // ENG-02: Stop (toolbar button or hotkey) is a manual intervention — the
    // coordinator cancels any armed auto-play, then stops the search.
    analysisPanel_.engineStatus().requestPause();
    coordinator_.stopAnalysis();
}

// ── UI-06: "Engine plays <side>" auto-move ───────────────────────────────────
void MainWindow::onSetEnginePlays(EnginePlaysSide side)
{
    if (!coordinator_.setEnginePlays(side)) { maybeStartAutoMove(); return; }
    // Persist alongside the other config blocks (same pattern as onSettings()).
    // STATE-04: pass GameSetupConfig too so rule / board_size aren't wiped.
    SettingsStorage::save(gameState_.engineConfig(), gameState_.viewConfig(),
                          gameState_.matchConfig(),
                          {gameState_.rule(), gameState_.boardSize()});
    maybeStartAutoMove();
}

void MainWindow::syncEnginePlaysMenu()
{
    if (!enginePlaysAction_) return;
    const char *state = "off";
    switch (gameState_.matchConfig().enginePlays) {
        case EnginePlaysSide::Black: state = "black"; break;
        case EnginePlaysSide::White: state = "white"; break;
        case EnginePlaysSide::Off:   state = "off";   break;
    }
    enginePlaysAction_->change_state(Glib::Variant<Glib::ustring>::create(state));
}

// ── ANLZ-01: Analyze Mode (continuous background analysis) ────────────────────
void MainWindow::onToggleAnalyzeMode(bool active)
{
    ViewConfig vc = gameState_.viewConfig();
    if (vc.analyzeMode != active) {
        vc.analyzeMode = active;
        gameState_.setViewConfig(vc);
        // STATE-02: save() rewrites the whole file — pass every config block,
        // exactly like onSetEnginePlays(). persistGameSetup() already does this.
        persistGameSetup();
    }

    // Keep both toggle surfaces (menu checkbox + panel button) consistent.
    syncAnalyzeModeMenu();

    // ARCH-02: on => forced restart (ANLZ-07); off => stop search only, no
    // ENG-02 revert (Q7). Decision logic lives in AnalysisCoordinator.
    coordinator_.onAnalyzeModeToggled(active);
}

void MainWindow::syncAnalyzeModeMenu()
{
    const bool on = gameState_.viewConfig().analyzeMode;
    if (analyzeModeAction_)
        analyzeModeAction_->set_state(Glib::Variant<bool>::create(on));  // no re-emit
    analysisPanel_.engineStatus().setAnalyzeModeActive(on);
}

// ── PROTO-06: live search-overlay View-menu toggles ──────────────────────────
void MainWindow::onToggleSearchOverlay(bool active)
{
    ViewConfig vc = gameState_.viewConfig();
    if (vc.showSearchOverlay != active) {
        vc.showSearchOverlay = active;
        gameState_.setViewConfig(vc);
        // STATE-02: save() rewrites the whole file — persistGameSetup() passes
        // every config block, same as onToggleAnalyzeMode().
        persistGameSetup();
    }
    syncSearchOverlayMenu();
    boardViewModel_.update();
    boardView_.queueRedraw();
}

void MainWindow::onToggleSearchWinrate(bool active)
{
    ViewConfig vc = gameState_.viewConfig();
    if (vc.showSearchWinrate != active) {
        vc.showSearchWinrate = active;
        gameState_.setViewConfig(vc);
        persistGameSetup();
    }
    syncSearchOverlayMenu();
    boardViewModel_.update();
    boardView_.queueRedraw();
}

void MainWindow::syncSearchOverlayMenu()
{
    const auto &v = gameState_.viewConfig();
    if (searchOverlayAction_)
        searchOverlayAction_->set_state(Glib::Variant<bool>::create(v.showSearchOverlay));
    if (searchWinrateAction_)
        searchWinrateAction_->set_state(Glib::Variant<bool>::create(v.showSearchWinrate));
}

void MainWindow::onUndoAll()
{
    gameState_.undoAll();
}

void MainWindow::onUndo()
{
    gameState_.undoMove();
}

void MainWindow::onRedo()
{
    gameState_.redoMove();
}

void MainWindow::onRedoAll()
{
    gameState_.redoAll();
}
