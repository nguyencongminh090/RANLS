#include "bottom_panel.h"
#include "theme.h"

#include "command/command_completer.h"
#include "i18n/i18n.h"

#include <algorithm>

namespace {
/// Batch-flush interval for the engine log. Balances "feels live" against
/// collapsing many rapid engine lines into one buffer transaction (RT-02).
constexpr unsigned kFlushIntervalMs = 50;
}  // namespace

BottomPanel::BottomPanel()
{
    add_css_class("bottom-panel");

    // ── Move Log tab ────────────────────────────────────────────────────────
    moveLogView_.set_editable(false);
    moveLogView_.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
    // UI-23: text no longer touches the panel edge. (Not applied to the
    // Engine Log: its gutter is painted against the buffer line positions.)
    moveLogView_.add_css_class("move-log");
    moveLogView_.set_left_margin(12);
    moveLogView_.set_right_margin(12);
    moveLogView_.set_top_margin(8);
    moveLogView_.set_bottom_margin(8);
    scrolledMoveLog_.set_policy(Gtk::PolicyType::AUTOMATIC, Gtk::PolicyType::AUTOMATIC);
    // UI-12: the TextView is the ScrolledWindow's DIRECT child (it implements
    // `Gtk::Scrollable`). Wrapping it in `EmptyStateOverlay` (a plain
    // `Gtk::Overlay`, a no-op passthrough since UI-08) made the ScrolledWindow
    // interpose an implicit `Gtk::Viewport`, so `scrollMoveLogToEnd`'s
    // `scroll_to` was a silent no-op and each new move fell off the bottom —
    // the identical bug fixed for the Engine Log in UI-10 (PR #4).
    scrolledMoveLog_.set_child(moveLogView_);
    append_page(scrolledMoveLog_, i18n::tr("Move Log"));

    // UI-12: one permanent right-gravity mark at the end of the Move Log buffer
    // — `scrollMoveLogToEnd` scrolls to THIS instead of creating and immediately
    // deleting a throwaway mark each append. GTK's scroll-to-mark is deferred
    // until after the post-insert relayout; deleting the mark before that pass
    // ran dropped the queued scroll and left new moves off the bottom.
    moveLogEndMark_ = moveLogView_.get_buffer()->create_mark(
        moveLogView_.get_buffer()->end(), /*left_gravity=*/false);

    // ── Engine Log tab ──────────────────────────────────────────────────────
    // UI-05: the TextView holds ONLY the raw engine payload (one line per
    // logical engine line). The direction/category tag (SEND/MESSAGE/…)
    // is painted by a sibling fixed-width DrawingArea gutter, like a text
    // editor's line-number column — visible and aligned, but not part of the
    // selectable text, so selecting rows and copying yields payload only.
    // The gutter paints each tag at its buffer line's live y-position, so it
    // cannot desync from its line on wrap/resize (replaces both the old
    // dual-TextView gutter split and the inline tagged-prefix approach — RT-02).
    engineLogView_.set_editable(false);
    engineLogView_.set_cursor_visible(false);
    engineLogView_.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
    engineLogView_.add_css_class("monospace");

    // UI-10: one permanent right-gravity mark at the end of the buffer. The
    // flush path scrolls to THIS mark rather than creating and immediately
    // deleting a throwaway one each tick — deleting the mark before GTK's
    // post-relayout deferred-scroll pass ran was dropping the queued scroll,
    // so a fast stream left the newest line off-screen.
    engineLogEndMark_ = engineLogView_.get_buffer()->create_mark(
        engineLogView_.get_buffer()->end(), /*left_gravity=*/false);

    gutterArea_.add_css_class("engine-gutter");
    gutterArea_.add_css_class("empty");  // UI-31: no divider beside an empty log
    gutterArea_.set_valign(Gtk::Align::FILL);
    gutterArea_.set_draw_func(sigc::mem_fun(*this, &BottomPanel::drawGutter));

    scrolledEngineLog_.set_policy(Gtk::PolicyType::AUTOMATIC, Gtk::PolicyType::AUTOMATIC);
    // UI-10: the TextView is the ScrolledWindow's DIRECT child. It must be —
    // `Gtk::TextView` implements `Gtk::Scrollable`, so the ScrolledWindow drives
    // the TextView's own vertical scroll and `engineLogView_.scroll_to(mark,…)`
    // actually moves the view. Wrapping it in `EmptyStateOverlay` (a plain
    // `Gtk::Overlay`, not `Gtk::Scrollable` — and a no-op passthrough since
    // UI-08) made the ScrolledWindow insert an implicit `Gtk::Viewport`: the
    // Viewport then scrolled while the TextView sat at full height inside it,
    // so every `scroll_to` on the TextView was a silent no-op and the log
    // stayed pinned to the FIRST line during analysis.
    scrolledEngineLog_.set_child(engineLogView_);
    scrolledEngineLog_.set_hexpand(true);
    scrolledEngineLog_.set_vexpand(true);

    // Repaint the gutter whenever the log scrolls or relayouts (resize/wrap
    // change the adjustment's range even when its value is unchanged).
    if (auto vadj = scrolledEngineLog_.get_vadjustment()) {
        vadj->signal_value_changed().connect([this] {
            gutterArea_.queue_draw();
            // UI-10: a value change we did NOT cause means the user moved the
            // view (wheel, scrollbar drag, keyboard) — re-derive the "follow
            // the tail" intent from where they landed: at the bottom => keep
            // sticking, scrolled up => stop until they come back down.
            //
            // While `programmaticScroll_` is set, the change is our own
            // auto-scroll or the front-trim (RT-02) shifting content — those
            // transiently read "not at bottom" against a mid-flush layout and
            // must NOT be mistaken for the user scrolling away (doing so was
            // latching stickiness permanently off).
            if (programmaticScroll_)
                return;
            stickToBottom_ =
                sticky_scroll::updateStickOnSettle(engineLogGeometry(), kBottomEpsilon);
        });
        vadj->signal_changed().connect([this] { gutterArea_.queue_draw(); });
    }

    engineLogRow_.append(gutterArea_);
    engineLogRow_.append(scrolledEngineLog_);
    engineLogRow_.set_hexpand(true);
    engineLogRow_.set_vexpand(true);

    // Batch flush: accumulate appendSend/appendRecv calls in pendingAppend_
    // and apply them to the GTK buffer in one transaction per tick, instead
    // of one transaction (plus a forced scroll/relayout) per line (RT-02).
    flushTimerConn_ = Glib::signal_timeout().connect(
        sigc::mem_fun(*this, &BottomPanel::flushPending), kFlushIntervalMs);

    // Command entry.
    commandEntry_.set_placeholder_text(i18n::tr("Type command…"));
    commandEntry_.signal_activate().connect([this]() {
        auto text = commandEntry_.get_text();
        if (text.empty())
            return;

        hideSuggestions();  // CONS-01: submit never accepts a suggestion (R3)
        commandHistory_.push_back(std::string(text));
        historyIdx_ = -1;

        std::string cmd(text);

        // CONS-02: pre-dispatch AutoCorrect. missingBangFix then normalizeCase
        // on the entry text; on any change, rewrite the entry visibly (a single
        // set_text is one undo step, so Ctrl+Z restores the original), append
        // exactly one MESSAGE-tag "corrected:" log line, then dispatch the
        // corrected string. `！` fullwidth bang and non-matching raw lines are
        // left untouched (command_completer handles both).
        if (commandNameProvider_) {
            if (auto fixed = command_completer::autoCorrect(cmd, commandNameProvider_())) {
                suppressSuggest_ = true;
                commandEntry_.set_text(*fixed);
                commandEntry_.set_position(-1);
                suppressSuggest_ = false;
                appendLogLine("MESSAGE", "corrected: " + *fixed, LogTagKind::RecvMessage);
                cmd = *fixed;
            }
        }

        // Forward to MainWindow/command layer, then clear (the entry still shows
        // the corrected text for the duration of the synchronous dispatch).
        signal_command_sent.emit(cmd);
        commandEntry_.set_text("");
    });

    // ── CONS-01: command-name AutoComplete ─────────────────────────────────
    // A custom popover (Gtk::EntryCompletion is gone in GTK4) anchored under
    // the entry, plus inline grey ghost-text for the current token. All of
    // this is a sibling of the Engine Log gutter+TextView row — it never
    // touches engineLogView_, the gutter, or flushPending() (UI-05).
    ghostLabel_.set_halign(Gtk::Align::START);
    ghostLabel_.set_valign(Gtk::Align::CENTER);
    ghostLabel_.add_css_class("dim-label");
    ghostLabel_.set_can_target(false);   // never steal a click from the entry
    ghostLabel_.set_visible(false);
    commandOverlay_.set_child(commandEntry_);
    // UI-31: on the overlay, not the entry, so the ghost text stays aligned.
    commandOverlay_.set_margin(8);
    commandOverlay_.add_overlay(ghostLabel_);

    suggestionList_.set_selection_mode(Gtk::SelectionMode::SINGLE);
    suggestionList_.add_css_class("cons01-suggestions");
    suggestionPopover_.set_child(suggestionList_);
    suggestionPopover_.set_parent(commandEntry_);
    suggestionPopover_.set_position(Gtk::PositionType::TOP);
    suggestionPopover_.set_has_arrow(false);
    suggestionPopover_.set_autohide(false);  // keep key events flowing to the entry
    suggestionList_.signal_row_activated().connect(
        [this](Gtk::ListBoxRow *row) {
            if (!row) return;
            suggestionSel_ = row->get_index();
            acceptSelectedSuggestion();
        });

    // Live suggestion refresh on every text change (Q2). `suppressSuggest_`
    // keeps our own programmatic set_text (Tab-complete, history nav) from
    // re-entering this.
    commandEntry_.property_text().signal_changed().connect(
        [this]() {
            if (suppressSuggest_) return;
            refreshSuggestions();
        });

    auto focusCtrl = Gtk::EventControllerFocus::create();
    focusCtrl->signal_leave().connect([this]() { hideSuggestions(); });
    commandEntry_.add_controller(focusCtrl);

    // Up/Down arrow for command history.
    auto keyCtrl = Gtk::EventControllerKey::create();
    keyCtrl->signal_key_pressed().connect(
        [this](guint keyval, guint, Gdk::ModifierType) -> bool {
            // CONS-01: while the suggestion popover is open, Tab/Up/Down/Enter/
            // Esc drive it; anything it does not consume falls through. With
            // the popover closed this branch is inert and the history logic
            // below is byte-for-byte unchanged (HC2).
            if (suggestOpen_ && handleSuggestionKey(keyval))
                return true;

            if (commandHistory_.empty()) return false;

            if (keyval == GDK_KEY_Up) {
                if (historyIdx_ < 0)
                    historyIdx_ = static_cast<int>(commandHistory_.size()) - 1;
                else if (historyIdx_ > 0)
                    historyIdx_--;
                commandEntry_.set_text(commandHistory_[historyIdx_]);
                commandEntry_.set_position(-1);
                return true;
            }
            if (keyval == GDK_KEY_Down) {
                if (historyIdx_ >= 0 &&
                    historyIdx_ < static_cast<int>(commandHistory_.size()) - 1) {
                    historyIdx_++;
                    commandEntry_.set_text(commandHistory_[historyIdx_]);
                } else {
                    historyIdx_ = -1;
                    commandEntry_.set_text("");
                }
                commandEntry_.set_position(-1);
                return true;
            }
            return false;
        },
        false);
    commandEntry_.add_controller(keyCtrl);

    engineLogBox_.append(engineLogRow_);
    engineLogBox_.append(commandOverlay_);  // CONS-01: entry + ghost-text overlay
    append_page(engineLogBox_, i18n::tr("Engine Log"));

    set_size_request(-1, 120);
}

BottomPanel::~BottomPanel()
{
    // Stop the RT-02 batch-flush timeout: sigc::mem_fun does not track object
    // lifetime, so a still-registered timer would call flushPending() on a
    // destroyed panel the next time the main context iterates. Harmless while
    // the panel lives for the whole app run, but the CONS-02 headless tests
    // build and tear down several panels in one process and pump the loop.
    flushTimerConn_.disconnect();

    // A Gtk::Popover with set_parent() must be explicitly unparented before
    // its parent widget is destroyed, or GTK warns on teardown.
    suggestionPopover_.unparent();
}

void BottomPanel::setCommandNameProvider(std::function<std::vector<std::string>()> provider)
{
    commandNameProvider_ = std::move(provider);
}

void BottomPanel::showEngineLog()
{
    set_current_page(page_num(engineLogBox_));
}

void BottomPanel::focusCommandEntry(const std::string &text)
{
    showEngineLog();
    commandEntry_.set_text(text);
    commandEntry_.grab_focus();
    commandEntry_.set_position(-1);
}

void BottomPanel::setCommandUsageProvider(std::function<std::string(const std::string &)> provider)
{
    commandUsageProvider_ = std::move(provider);
}

// ── CONS-01: command-entry AutoComplete ────────────────────────────────────

void BottomPanel::refreshSuggestions()
{
    const std::string text = std::string(commandEntry_.get_text());
    const int caret = commandEntry_.get_position();

    if (!commandNameProvider_ || !command_completer::shouldSuggest(text, caret)) {
        hideSuggestions();
        return;
    }

    // Re-query the registry every time (HC4): `.ptc` extension commands are
    // re-synced on every engine start/reload, so a cached snapshot goes stale.
    const std::string prefix = command_completer::currentPrefix(text);
    suggestionMatches_ = command_completer::matches(prefix, commandNameProvider_());
    tabCycle_ = -1;

    if (suggestionMatches_.empty()) {
        hideSuggestions();
        return;
    }

    if (suggestionSel_ < 0 || suggestionSel_ >= static_cast<int>(suggestionMatches_.size()))
        suggestionSel_ = 0;

    rebuildSuggestionRows();
    updateGhostText();

    suggestOpen_ = true;
    if (get_mapped()) {
        suggestionPopover_.set_pointing_to(
            Gdk::Rectangle(0, 0, commandEntry_.get_width(), commandEntry_.get_height()));
        suggestionPopover_.popup();
    }
}

void BottomPanel::rebuildSuggestionRows()
{
    while (auto *child = suggestionList_.get_first_child())
        suggestionList_.remove(*child);

    const std::size_t kMaxRows = 8;
    const std::size_t n = std::min(kMaxRows, suggestionMatches_.size());
    for (std::size_t i = 0; i < n; ++i) {
        const std::string &name = suggestionMatches_[i];
        std::string label = "!" + name;
        if (commandUsageProvider_) {
            const std::string usage = commandUsageProvider_(name);
            if (!usage.empty())
                label += "   " + usage;
        }
        auto *row = Gtk::make_managed<Gtk::Label>(label);
        row->set_halign(Gtk::Align::START);
        row->add_css_class("monospace");
        suggestionList_.append(*row);
    }

    if (auto *row = suggestionList_.get_row_at_index(suggestionSel_))
        suggestionList_.select_row(*row);
}

void BottomPanel::updateGhostText()
{
    const std::string text = std::string(commandEntry_.get_text());
    const std::string prefix = command_completer::currentPrefix(text);

    std::string ghost;
    if (suggestionMatches_.size() == 1
        && command_completer::toLower(suggestionMatches_.front())
               == command_completer::toLower(prefix)) {
        // Name is complete → show its usage string as a static arg hint (A3).
        if (commandUsageProvider_) {
            const std::string usage = commandUsageProvider_(suggestionMatches_.front());
            if (!usage.empty())
                ghost = "   " + usage;
        }
    } else {
        const std::string lcp = command_completer::longestCommonPrefix(suggestionMatches_);
        if (lcp.size() > prefix.size())
            ghost = lcp.substr(prefix.size());
    }

    if (ghost.empty()) {
        ghostLabel_.set_visible(false);
        return;
    }

    // Position the ghost right after the caret text. Measured with a layout
    // from the entry so family/size match; a few px of slack covers the
    // entry's internal padding.
    auto layout = commandEntry_.create_pango_layout(std::string(commandEntry_.get_text()));
    int w = 0, h = 0;
    layout->get_pixel_size(w, h);
    ghostLabel_.set_margin_start(w + 8);
    ghostLabel_.set_text(ghost);
    ghostLabel_.set_visible(true);
}

void BottomPanel::hideSuggestions()
{
    suggestOpen_ = false;
    suggestionSel_ = -1;
    tabCycle_ = -1;
    suggestionMatches_.clear();
    ghostLabel_.set_visible(false);
    suggestionPopover_.popdown();
}

void BottomPanel::moveSuggestionSelection(int delta)
{
    if (suggestionMatches_.empty()) return;
    const int n = static_cast<int>(suggestionMatches_.size());
    suggestionSel_ = std::clamp(suggestionSel_ + delta, 0, n - 1);
    if (auto *row = suggestionList_.get_row_at_index(suggestionSel_))
        suggestionList_.select_row(*row);
}

void BottomPanel::applyFirstToken(const std::string &name, bool trailingSpace)
{
    const std::string text = std::string(commandEntry_.get_text());
    std::size_t s = 0;
    while (s < text.size()
           && std::isspace(static_cast<unsigned char>(text[s])))
        ++s;
    std::size_t bangLen = 0;
    command_completer::startsWithBang(text.substr(s), bangLen);
    std::size_t tokEnd = s + bangLen;
    while (tokEnd < text.size()
           && !std::isspace(static_cast<unsigned char>(text[tokEnd])))
        ++tokEnd;

    const std::string lead = text.substr(0, s);
    const std::string bang = (bangLen == command_completer::fullwidthBang().size())
                                 ? command_completer::fullwidthBang()
                                 : std::string("!");
    std::string rest = text.substr(tokEnd);

    std::string out = lead + bang + name;
    if (trailingSpace && (rest.empty() || rest.front() != ' '))
        out += ' ';
    const int caret = static_cast<int>(out.size());
    out += rest;

    suppressSuggest_ = true;
    commandEntry_.set_text(out);
    commandEntry_.set_position(caret);
    suppressSuggest_ = false;
}

void BottomPanel::completeOrCycle()
{
    if (suggestionMatches_.empty()) return;

    const std::string text = std::string(commandEntry_.get_text());
    const std::string prefix = command_completer::currentPrefix(text);
    const std::string lcp = command_completer::longestCommonPrefix(suggestionMatches_);

    if (command_completer::toLower(lcp).size()
        > command_completer::toLower(prefix).size()) {
        // Grow to the longest common prefix first.
        const bool unique = suggestionMatches_.size() == 1;
        applyFirstToken(lcp, unique);
    } else {
        // Already at the LCP → cycle to the next candidate.
        tabCycle_ = (tabCycle_ + 1) % static_cast<int>(suggestionMatches_.size());
        suggestionSel_ = tabCycle_;
        applyFirstToken(suggestionMatches_[tabCycle_],
                        /*trailingSpace=*/suggestionMatches_.size() == 1);
    }
    refreshSuggestions();  // re-derive matches / ghost against the new text
}

void BottomPanel::acceptSelectedSuggestion()
{
    if (suggestionSel_ < 0
        || suggestionSel_ >= static_cast<int>(suggestionMatches_.size()))
        return;
    applyFirstToken(suggestionMatches_[suggestionSel_], /*trailingSpace=*/true);
    hideSuggestions();
}

bool BottomPanel::handleSuggestionKey(unsigned int keyval)
{
    switch (keyval) {
        case GDK_KEY_Escape:
            hideSuggestions();  // entry text left exactly as typed (A5/R5)
            return true;
        case GDK_KEY_Up:
            moveSuggestionSelection(-1);
            return true;
        case GDK_KEY_Down:
            moveSuggestionSelection(+1);
            return true;
        case GDK_KEY_Tab:
        case GDK_KEY_ISO_Left_Tab:
            completeOrCycle();
            return true;
        case GDK_KEY_Return:
        case GDK_KEY_KP_Enter:
            acceptSelectedSuggestion();  // into the entry, does NOT submit (R3)
            return true;
        default:
            return false;
    }
}

void BottomPanel::drawGutter(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height)
{
    // Paint the tags in the exact font (family + size) the Engine Log's
    // TextView resolved from its `monospace` CSS class, so a gutter tag lines
    // up visually with the log row it labels instead of guessing "Monospace 11".
    const Pango::FontDescription fontDesc =
        engineLogView_.get_pango_context()->get_font_description();

    // Fixed column width: wide enough for the longest tag, computed once.
    if (gutterWidth_ == 0) {
        auto probe = gutterArea_.create_pango_layout("MESSAGE");
        probe->set_font_description(fontDesc);
        int w = 0, h = 0;
        probe->get_pixel_size(w, h);
        gutterWidth_ = w + 12;
        // UI-24: set the CONTENT width. set_size_request() includes the
        // `.engine-gutter` CSS padding + border (9px), so the draw area was
        // narrower than the tag drawn at x = 6 and its last letter was clipped.
        gutterArea_.set_content_width(gutterWidth_);
        return;  // a repaint follows the resize
    }

    const auto &lines = engineLogModel_.lines();
    if (lines.empty())
        return;

    const auto send = theme::color(gutterArea_, "ranls_accent");
    const auto message = theme::color(gutterArea_, "ranls_message");
    const auto coord = theme::color(gutterArea_, "ranls_warning");
    const auto error = theme::color(gutterArea_, "ranls_error");
    const auto output = theme::color(gutterArea_, "ranls_ready");

    auto  vadj      = scrolledEngineLog_.get_vadjustment();
    double scrollY  = vadj ? vadj->get_value() : 0.0;

    // First buffer line at/above the top of the viewport, then walk down
    // until we're past the bottom. O(visible lines), not O(buffer).
    Gtk::TextBuffer::iterator iter;
    int lineTop = 0;
    engineLogView_.get_line_at_y(iter, static_cast<int>(scrollY), lineTop);

    for (; !iter.is_end(); iter.forward_line()) {
        int yb = 0, lh = 0;
        engineLogView_.get_line_yrange(iter, yb, lh);

        const double y = yb - scrollY;
        if (y > height)
            break;
        if (y + lh < 0)
            continue;

        const std::size_t idx = static_cast<std::size_t>(iter.get_line());
        if (idx >= lines.size())
            break;  // payload contained a newline — stop rather than misalign

        const auto &line   = lines[idx];
        auto        layout = gutterArea_.create_pango_layout(line.prefix);
        layout->set_font_description(fontDesc);

        switch (line.tag) {
            case LogTagKind::Send:        theme::source(cr, send); break;
            case LogTagKind::RecvMessage: theme::source(cr, message); break;
            case LogTagKind::RecvCoord:   theme::source(cr, coord); break;
            case LogTagKind::RecvError:   theme::source(cr, error); break;
            case LogTagKind::RecvOutput:  theme::source(cr, output); break;
        }
        cr->move_to(6.0, y);
        layout->show_in_cairo_context(cr);
    }

    (void)width;
}

void BottomPanel::scrollMoveLogToEnd()
{
    // yalign 1.0 pins the target to the bottom edge so the freshly-appended
    // last line is fully visible, not just scrolled minimally into view. The
    // scroll is to `moveLogEndMark_` (a persistent right-gravity mark), and it
    // is re-issued once on the next idle so it survives GTK's deferred
    // scroll-to-mark pass after the insert relayout — an immediate-only scroll
    // runs against a stale TextView height during a fast burst and lands short.
    if (!moveLogEndMark_)
        return;
    moveLogView_.scroll_to(moveLogEndMark_, 0.0, 0.0, 1.0);
    // GTK4's GtkScrolledWindow answers `scroll_to` with a multi-frame kinetic
    // animation of the vadjustment, not an instant set, so after a fast burst
    // append the view is still mid-animation and lands a few px short of the
    // newest move. Snap the adjustment directly, exactly as
    // scrollEngineLogToBottom() does (UI-14) — the Move Log always follows the
    // bottom (UI-12), so there is no "is the user at the bottom" check here.
    if (auto vadj = scrolledMoveLog_.get_vadjustment()) {
        const double maxValue = vadj->get_upper() - vadj->get_page_size();
        if (maxValue > vadj->get_value())
            vadj->set_value(maxValue);
    }
    if (!moveLogScrollIdlePending_) {
        moveLogScrollIdlePending_ = true;
        // track_obj ties the idle slot to this widget's lifetime: if the
        // BottomPanel is destroyed before the idle runs (window torn down
        // mid-stream — routine in the test suite, possible on a real WM
        // close), the slot is disconnected instead of dereferencing a freed
        // `this` inside scroll_to (PORT-03: surfaced by the mock_engine
        // harness; was the "ui12 scroll" intermittent crash).
        Glib::signal_idle().connect_once(sigc::track_obj([this] {
            moveLogScrollIdlePending_ = false;
            if (moveLogEndMark_)
                moveLogView_.scroll_to(moveLogEndMark_, 0.0, 0.0, 1.0);
            if (auto vadj = scrolledMoveLog_.get_vadjustment()) {
                const double maxValue = vadj->get_upper() - vadj->get_page_size();
                if (maxValue > vadj->get_value())
                    vadj->set_value(maxValue);
            }
        }, *this));
    }
}

sticky_scroll::ScrollGeometry BottomPanel::engineLogGeometry() const
{
    auto adj = scrolledEngineLog_.get_vadjustment();
    if (!adj)
        return {};
    return {adj->get_value(), adj->get_page_size(), adj->get_upper()};
}

void BottomPanel::scrollEngineLogToBottom()
{
    if (!engineLogEndMark_)
        return;

    // Scroll now (handles the case where layout is already current)…
    engineLogView_.scroll_to(engineLogEndMark_, 0.0, 0.0, 1.0);

    // GtkScrolledWindow answers `scroll_to` with a kinetic animation of the
    // vadjustment lasting several frame-clock ticks (tens to ~150ms for a
    // large jump), not an instant set. `programmaticScroll_` is cleared below
    // on the very next idle — ms after this call, long before that animation
    // settles — so the animation's own intermediate frames fire
    // `value_changed` with the guard already down and get mistaken for the
    // user scrolling away, latching `stickToBottom_` off before the view
    // actually reaches bottom (a burst followed within ~50ms by another
    // burst, e.g. a protocol SEND immediately answered by the engine, lands
    // squarely inside that window). Snapping the adjustment's value directly
    // makes the jump immediate and skips the animation (and its transient
    // mid-flight reads) entirely.
    if (auto vadj = scrolledEngineLog_.get_vadjustment()) {
        const double maxValue = vadj->get_upper() - vadj->get_page_size();
        if (maxValue > vadj->get_value())
            vadj->set_value(maxValue);
    }

    // …and once more on the next idle, after GTK has processed the relayout
    // triggered by this tick's insert. During a fast stream the immediate
    // scroll above runs against a stale TextView height and lands short; the
    // deferred re-issue against the SAME persistent mark catches up. This does
    // not re-check "is the user at the bottom" — the decision to stick was
    // already made by the caller before the insert.
    if (!scrollIdlePending_) {
        scrollIdlePending_ = true;
        // track_obj: disconnect (not crash) if BottomPanel dies before this
        // idle fires — see the note in scrollMoveLogToEnd() (PORT-03).
        Glib::signal_idle().connect_once(sigc::track_obj([this] {
            scrollIdlePending_ = false;
            if (engineLogEndMark_)
                engineLogView_.scroll_to(engineLogEndMark_, 0.0, 0.0, 1.0);
            if (auto vadj = scrolledEngineLog_.get_vadjustment()) {
                const double maxValue = vadj->get_upper() - vadj->get_page_size();
                if (maxValue > vadj->get_value())
                    vadj->set_value(maxValue);
            }
            // This tick's programmatic scrolling is done — value_changed may
            // now be trusted as a real user action again.
            programmaticScroll_ = false;
        }, *this));
    }
}

bool BottomPanel::flushPending()
{
    if (pendingAppend_.empty())
        return true;  // Nothing to do this tick; keep the timer alive.

    std::vector<EngineLogLine> toApply;
    toApply.swap(pendingAppend_);

    // UI-10: decide stickiness from the remembered intent, falling back to the
    // pre-insert geometry. A single stale "not at bottom" reading on the flush
    // tick must not silently disable auto-scroll (that was the bug).
    const bool wantStick = sticky_scroll::shouldStickToBottom(
        stickToBottom_, engineLogGeometry(), kBottomEpsilon);

    // Everything from here to the trailing scroll is our own doing: the buffer
    // insert, the RT-02 front-trim, and the auto-scroll all move the
    // vadjustment. Suppress the value_changed "did the user scroll away?"
    // check for the duration so a mid-flush transient can't latch stickiness
    // off. Cleared on the scroll's trailing idle (or the plain idle below when
    // we are not sticking this tick).
    programmaticScroll_ = true;

    // Route every queued line through the bounded model first so it is the
    // single source of truth for how many lines are dropped.
    const auto previousErrors = retainedErrors();
    const auto previousSize = engineLogModel_.size();
    for (auto &line : toApply)
        engineLogModel_.push(std::move(line));

    // Only insert survivors, even when one burst exceeds the cap. Separate
    // logical rows by index so a blank first payload still gets a gutter row.
    const auto &lines = engineLogModel_.lines();
    const auto kept = lines.size() - std::min(lines.size(), toApply.size());
    std::string payload;
    for (auto i = kept; i < lines.size(); ++i) {
        if (i) payload += '\n';
        payload += logLineClipboardText(lines[i]);
    }

    auto buf = engineLogView_.get_buffer();
    buf->begin_user_action();
    if (kept < previousSize) {
        auto cut = kept ? buf->get_iter_at_line(previousSize - kept) : buf->end();
        buf->erase(buf->begin(), cut);
    }
    buf->insert(buf->end(), payload);
    buf->end_user_action();
    gutterArea_.remove_css_class("empty");
    if (previousErrors != retainedErrors()) signal_errors_changed.emit();

    if (wantStick) {
        scrollEngineLogToBottom();  // clears programmaticScroll_ on its idle
    } else {
        // Not scrolling this tick — just drop the suppression once the trim's
        // value_changed (if any) has drained.
        Glib::signal_idle().connect_once(
            sigc::track_obj([this] { programmaticScroll_ = false; }, *this)); // PORT-03
    }

    gutterArea_.queue_draw();

    return true;
}

void BottomPanel::appendLogLine(const Glib::ustring &prefix, const Glib::ustring &text, LogTagKind tag)
{
    pendingAppend_.push_back(EngineLogLine{std::string(prefix), std::string(text), tag});
}

void BottomPanel::appendSend(const Glib::ustring &text)
{
    appendLogLine("SEND", text, LogTagKind::Send);
}

void BottomPanel::appendRecv(const Glib::ustring &group, const Glib::ustring &text)
{
    LogTagKind tag = LogTagKind::RecvOutput;
    Glib::ustring prefix = group;

    if (group == "Message") {
        tag = LogTagKind::RecvMessage;
    } else if (group == "Debug" || group == "Strat") {
        tag = LogTagKind::RecvMessage;
    } else if (group == "Coord") {
        tag = LogTagKind::RecvCoord;
    } else if (group == "Error") {
        tag = LogTagKind::RecvError;
    } else {
        tag = LogTagKind::RecvOutput;
        prefix = "OUTPUT";
    }

    appendLogLine(prefix.uppercase(), text, tag);
}

void BottomPanel::appendMoveLog(const Glib::ustring &text)
{
    auto buf = moveLogView_.get_buffer();
    buf->insert(buf->end(), text);
    // UI-12: always follow the newest move to the bottom. The "don't yank a
    // user who scrolled up" behaviour (UI-10's remembered-intent + value_changed
    // machinery) is deliberately out of scope here — the Move Log is appended in
    // bursts (a saved game replays every move at once), and a single short-landed
    // scroll mid-burst would latch a naive pre-append at-bottom check permanently
    // off. See docs/todo/UI-12-*.md.
    scrollMoveLogToEnd();
}

void BottomPanel::clear()
{
    moveLogView_.get_buffer()->set_text("");
}

// I18N-02: tab titles + command placeholder follow the UI language (the log
// lines themselves stay English: they are engine / protocol text).
void BottomPanel::retranslate()
{
    set_tab_label_text(scrolledMoveLog_, i18n::tr("Move Log"));
    set_tab_label_text(engineLogBox_, i18n::tr("Engine Log"));
    commandEntry_.set_placeholder_text(i18n::tr("Type command…"));
}

void BottomPanel::clearEngineLog()
{
    pendingAppend_.clear();
    const bool hadErrors = retainedErrors() != 0;
    engineLogModel_.clear();
    if (hadErrors) signal_errors_changed.emit();
    engineLogView_.get_buffer()->set_text("");
    // UI-10: an empty log is trivially "at the bottom" — resume stickiness so
    // the next analysis run follows its output from the first line.
    stickToBottom_      = true;
    programmaticScroll_ = false;
    gutterArea_.add_css_class("empty");
    gutterArea_.queue_draw();
}
