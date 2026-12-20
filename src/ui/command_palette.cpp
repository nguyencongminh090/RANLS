#include "ui/command_palette.h"

#include "command/palette_recent.h"
#include "i18n/i18n.h"
#include "ui/palette_catalog.h"

#include <algorithm>

namespace {
constexpr int kMaxRows = 8;

// PAL-04: one line documenting the scope prefixes (placeholder + empty state).
std::string prefixHelp() { return i18n::tr("!  commands     >  actions     @  settings"); }

std::string scopeName(const palette_search::Scope &s)
{
    switch (s.prefix) {
    case '!': return i18n::tr("Commands");
    case '>': return i18n::tr("Actions");
    case '@': return i18n::tr("Settings");
    default: return i18n::tr("Actions + settings");
    }
}

// I18N-04: the result-group badge follows the UI language. Entry::group stays the
// English word (it is a ranking field); only this label is translated.
std::string groupLabel(const std::string &group)
{
    if (group == "Action")
        return i18n::tr("Action");
    if (group == "Setting")
        return i18n::tr("Setting");
    if (group == "Command")
        return i18n::tr("Command");
    return group;
}
}  // namespace

CommandPalette::CommandPalette(Gtk::Widget &anchor, const std::string &lexiconTsv)
    : anchor_(anchor), lexiconTsv_(lexiconTsv)
{
    popover_.set_parent(anchor_);
    popover_.set_has_arrow(false);
    popover_.set_autohide(true);
    popover_.set_position(Gtk::PositionType::BOTTOM);
    popover_.add_css_class("palette-popover");

    entry_.set_hexpand(true);
    scopeChip_.add_css_class("chip");
    scopeChip_.add_css_class("palette-scope");
    scopeChip_.set_valign(Gtk::Align::CENTER);
    retranslate();
    entryRow_.append(entry_);
    entryRow_.append(scopeChip_);

    list_.set_selection_mode(Gtk::SelectionMode::BROWSE);
    list_.set_activate_on_single_click(true);
    list_.add_css_class("palette-list");
    scroller_.set_child(list_);
    scroller_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    scroller_.set_min_content_height(40);
    scroller_.set_max_content_height(360);
    scroller_.set_propagate_natural_height(true);

    box_.set_margin(8);
    box_.append(entryRow_);
    box_.append(scroller_);
    hintLabel_.add_css_class("caption");
    box_.append(hintLabel_);
    popover_.set_child(box_);

    entry_.signal_changed().connect([this]() {
        if (!suppress_)
            refresh();
    });
    list_.signal_row_activated().connect([this](Gtk::ListBoxRow *row) { runRow(row); });

    // One key controller on the entry (capture phase so Up/Down reach us before
    // the text widget moves the caret). Returns true only for keys it consumes.
    auto keys = Gtk::EventControllerKey::create();
    keys->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    keys->signal_key_pressed().connect(
        [this](guint keyval, guint, Gdk::ModifierType) { return onKey(keyval); }, false);
    entry_.add_controller(keys);
    entry_.signal_activate().connect([this]() { runSelected(); });

    popover_.signal_closed().connect([this]() {
        // Restore focus to whatever had it before open() (if it still exists).
        if (prevFocus_) {
            GtkWidget *w = prevFocus_;
            g_object_remove_weak_pointer(G_OBJECT(w), reinterpret_cast<gpointer *>(&prevFocus_));
            prevFocus_ = nullptr;
            gtk_widget_grab_focus(w);
        }
    });
}

CommandPalette::~CommandPalette()
{
    if (prevFocus_)
        g_object_remove_weak_pointer(G_OBJECT(prevFocus_), reinterpret_cast<gpointer *>(&prevFocus_));
    popover_.unparent();
}

void CommandPalette::setItemsProvider(std::function<std::vector<PaletteItem>()> provider)
{
    itemsProvider_ = std::move(provider);
}

void CommandPalette::setRecentProvider(std::function<std::vector<std::string>()> provider)
{
    recentProvider_ = std::move(provider);
}

void CommandPalette::open()
{
    items_  = itemsProvider_ ? itemsProvider_() : std::vector<PaletteItem>{};
    recent_ = recentProvider_ ? recentProvider_() : std::vector<std::string>{};
    std::vector<palette_search::Entry> entries;
    entries.reserve(items_.size());
    for (const auto &it : items_)
        entries.push_back(it.entry);
    index_ = std::make_unique<palette_search::Index>(std::move(entries), palette_search::Lexicon::parse(lexiconTsv_));

    if (auto *root = anchor_.get_root()) {
        if (GtkWidget *f = gtk_window_get_focus(GTK_WINDOW(root->gobj()))) {
            if (prevFocus_)
                g_object_remove_weak_pointer(G_OBJECT(prevFocus_), reinterpret_cast<gpointer *>(&prevFocus_));
            prevFocus_ = f;
            g_object_add_weak_pointer(G_OBJECT(f), reinterpret_cast<gpointer *>(&prevFocus_));
        }
    }

    const int w = anchor_.get_width();
    box_.set_size_request(std::clamp(w - 64, 260, 560), -1);
    scroller_.set_max_content_height(std::clamp(anchor_.get_height() - 160, 80, 360));
    popover_.set_pointing_to(Gdk::Rectangle(w / 2, 56, 1, 1));

    suppress_ = true;
    entry_.set_text("");
    suppress_ = false;
    refresh();
    popover_.popup();
    entry_.grab_focus();
}

void CommandPalette::close()
{
    popover_.popdown();
}

void CommandPalette::setQuery(const std::string &text)
{
    entry_.set_text(text);  // fires signal_changed -> refresh()
    if (text.empty())
        refresh();
}

// The open list also needs new primary and secondary labels after a language change.
void CommandPalette::retranslate()
{
    entry_.set_placeholder_text(i18n::tr("Search…"));
    gtk_accessible_update_property(GTK_ACCESSIBLE(entry_.gobj()), GTK_ACCESSIBLE_PROPERTY_LABEL,
                                   i18n::tr("Search commands and settings").c_str(), -1);
    hintLabel_.set_text(prefixHelp());
    scopeChip_.set_text(scopeText());
    if (isOpen()) {
        // Only labels change. Keep the active query, ordering and keyboard target.
        const auto *row = list_.get_selected_row();
        const int selected = row ? row->get_index() : -1;
        const auto rows = rowItem_;
        rebuildRows(rows);
        if (selected >= 0)
            moveSelection(selected);
    }
}

std::string CommandPalette::scopeText() const
{
    return scopeName(palette_search::parseScope(entry_.get_text()));
}

std::string CommandPalette::emptyStateText() const
{
    const auto scope = palette_search::parseScope(entry_.get_text());
    if (scope.rest.empty() && !scope.prefix)
        return i18n::tr("Type to search — try \"settings\" or \"cài đặt\"") + "\n" + prefixHelp();
    if (!scope.prefix)
        return i18n::tr("No matching actions or settings.\nTry ! to search console commands.") + "\n" + prefixHelp();
    return (scope.prefix == '!'   ? i18n::tr("No matching commands.")
            : scope.prefix == '>' ? i18n::tr("No matching actions.")
                                  : i18n::tr("No matching settings.")) +
           "\n" + prefixHelp();
}

std::vector<std::string> CommandPalette::resultTitles() const
{
    return rowTitle_;
}

std::vector<std::string> CommandPalette::resultIds() const
{
    std::vector<std::string> ids;
    for (std::size_t i : rowItem_)
        ids.push_back(items_[i].entry.id);
    return ids;
}

void CommandPalette::refresh()
{
    std::vector<std::size_t> shown;
    if (!index_) {
        rebuildRows(shown);
        return;
    }
    const std::string q = entry_.get_text();
    scopeChip_.set_text(scopeText());
    if (q.find_first_not_of(" \t") == std::string::npos) {
        // Empty query: the recently run items, newest first (UI kinds only, like
        // any unprefixed search; console commands are reached with '!').
        for (const auto &id : recent_)
            for (std::size_t i = 0; i < items_.size(); ++i)
                if (items_[i].entry.id == id && (palette_search::kindBit(items_[i].entry.kind) & palette_search::kUiKinds) &&
                    shown.size() < kMaxRows) {
                    shown.push_back(i);
                    break;
                }
    } else {
        auto hits = index_->search(q, kMaxRows);
        palette_recent::applyRecency(hits, *index_, recent_);
        for (const auto &h : hits)
            shown.push_back(h.index);
    }
    rebuildRows(shown);
    // Every new query selects row zero, even if the new list is just as long.
    scroller_.get_vadjustment()->set_value(0);
}

void CommandPalette::rebuildRows(const std::vector<std::size_t> &itemIndexes)
{
    while (auto *child = list_.get_first_child())
        list_.remove(*child);
    rowItem_ = itemIndexes;
    rowTitle_.clear();
    hintLabel_.set_visible(!itemIndexes.empty());  // the empty state lists the prefixes itself

    if (itemIndexes.empty()) {
        auto *lbl = Gtk::make_managed<Gtk::Label>(emptyStateText());
        lbl->set_wrap(true);
        lbl->set_justify(Gtk::Justification::CENTER);
        lbl->add_css_class("dim-label");
        lbl->set_margin(10);
        auto *row = Gtk::make_managed<Gtk::ListBoxRow>();
        row->set_child(*lbl);
        row->set_selectable(false);
        row->set_activatable(false);
        list_.append(*row);
        return;
    }

    for (std::size_t idx : itemIndexes) {
        const PaletteItem &it = items_[idx];
        auto *row  = Gtk::make_managed<Gtk::ListBoxRow>();
        auto *hbox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
        hbox->set_margin(6);

        auto *texts = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
        texts->set_hexpand(true);
        // I18N-04: primary line = title in the UI language (search data is untouched);
        // the dim line is the other language, hinting that both are searchable.
        const std::string shown = palette_catalog::displayTitle(it.entry);
        rowTitle_.push_back(shown);
        auto *title = Gtk::make_managed<Gtk::Label>(shown);
        title->set_halign(Gtk::Align::START);
        title->set_xalign(0.f);
        title->set_ellipsize(Pango::EllipsizeMode::END);
        title->set_tooltip_text(shown);
        title->add_css_class("field-heading");
        texts->append(*title);
        const std::string &other = i18n::currentLanguage() == "en" ? it.entry.titleVi : it.entry.titleEn;
        if (!other.empty() && other != shown) {
            auto *vi = Gtk::make_managed<Gtk::Label>(other);
            vi->set_halign(Gtk::Align::START);
            vi->set_xalign(0.f);
            vi->add_css_class("dim-label");
            vi->set_ellipsize(Pango::EllipsizeMode::END);
            texts->append(*vi);
        }
        hbox->append(*texts);

        if (!it.shortcut.empty()) {
            auto *sc = Gtk::make_managed<Gtk::Label>(it.shortcut);
            sc->add_css_class("palette-shortcut");
            sc->set_valign(Gtk::Align::CENTER);
            hbox->append(*sc);
        }
        auto *kind = Gtk::make_managed<Gtk::Label>(groupLabel(it.entry.group));
        kind->add_css_class("palette-kind");
        kind->set_valign(Gtk::Align::CENTER);
        hbox->append(*kind);

        row->set_child(*hbox);
        row->set_sensitive(it.entry.enabled);
        list_.append(*row);
    }
    if (auto *first = list_.get_row_at_index(0))
        list_.select_row(*first);
}

void CommandPalette::moveSelection(int delta)
{
    if (rowItem_.empty())
        return;
    auto *cur = list_.get_selected_row();
    int   idx = cur ? cur->get_index() : -1;
    idx = std::clamp(idx + delta, 0, static_cast<int>(rowItem_.size()) - 1);
    if (auto *row = list_.get_row_at_index(idx)) {
        list_.select_row(*row);
        // Keyboard focus stays in SearchEntry, so the scroller cannot follow
        // focus to reveal the highlighted result on a short display.
        if (row->get_mapped()) {
            const auto bounds = row->get_allocation();
            scroller_.get_vadjustment()->clamp_page(bounds.get_y(), bounds.get_y() + bounds.get_height());
        }
    }
}

bool CommandPalette::onKey(guint keyval)
{
    switch (keyval) {
    case GDK_KEY_Down:
        moveSelection(+1);
        return true;
    case GDK_KEY_Up:
        moveSelection(-1);
        return true;
    case GDK_KEY_Escape:
        close();
        return true;
    default:
        return false;
    }
}

bool CommandPalette::runSelected()
{
    if (auto *row = list_.get_selected_row()) {
        runRow(row);
        return true;
    }
    return false;
}

void CommandPalette::runRow(Gtk::ListBoxRow *row)
{
    if (!row)
        return;
    const int idx = row->get_index();
    if (idx < 0 || idx >= static_cast<int>(rowItem_.size()))
        return;
    const PaletteItem item = items_[rowItem_[static_cast<std::size_t>(idx)]];  // copy: close() may rebuild
    if (!item.entry.enabled)
        return;
    close();  // the popover's closed handler restores the previous focus...
    // ...and the action runs afterwards, from an idle, so one that moves focus
    // itself (Settings dialog, Engine Log entry) is not overridden by that restore.
    Glib::signal_idle().connect_once([this, item]() {
        signal_item_run.emit(item.entry.id);
        if (item.run)
            item.run();
    });
}
