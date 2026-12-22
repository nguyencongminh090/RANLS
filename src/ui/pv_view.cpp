#include "pv_view.h"
#include "analysis_display.h"

#include "i18n/i18n.h"

static std::string coordStr(Coord c, int boardSize)
{
    if (!c.isValid(boardSize)) return "?";
    return std::string(1, 'A' + c.x) + std::to_string(boardSize - c.y);
}

struct PVView::Row : Gtk::Box {
    PVView &owner;
    Glib::RefPtr<Slot> slot;
    sigc::connection changed;
    Gtk::Label rank, score, depth, nodes, moves, details;
    Gtk::ProgressBar bar;
    Gtk::Box line{Gtk::Orientation::HORIZONTAL, 8};
    Gtk::Box evaluation{Gtk::Orientation::VERTICAL};
    bool hovering = false;

    explicit Row(PVView &parent) : Gtk::Box(Gtk::Orientation::VERTICAL), owner(parent)
    {
        property_accessible_role() = Gtk::Accessible::Role::GROUP;
        add_css_class("pv-line");
        set_focusable(true);
        rank.add_css_class("pv-index");
        score.add_css_class("pv-score");
        score.set_width_chars(13);
        bar.add_css_class("pv-bar");
        evaluation.append(score);
        evaluation.append(bar);
        line.append(rank);
        line.append(evaluation);
        depth.set_width_chars(6);
        nodes.set_width_chars(7);
        line.append(depth);
        line.append(nodes);
        moves.set_hexpand(true);
        moves.set_xalign(0);
        moves.set_ellipsize(Pango::EllipsizeMode::END);
        moves.add_css_class("pv-moves");
        line.append(moves);
        append(line);
        details.set_xalign(0);
        details.set_wrap(true);
        details.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
        details.set_max_width_chars(1);
        details.add_css_class("caption");
        details.set_visible(false);
        append(details);
        auto pointer = Gtk::EventControllerMotion::create();
        pointer->signal_enter().connect([this](double, double) { hovering = true; preview(); });
        pointer->signal_leave().connect([this] { hovering = false; if (!has_focus()) clear(); });
        add_controller(pointer);
        property_has_focus().signal_changed().connect([this] {
            details.set_visible(has_focus());
            if (has_focus()) preview();
            else if (!hovering) clear();
        });
    }

    void preview()
    {
        if (!slot) return;
        owner.preview_ = this;
        owner.signal_pv_hovered.emit(slot->line.moves);
    }

    void clear()
    {
        if (owner.preview_ != this) return;
        owner.preview_ = nullptr;
        owner.signal_pv_hover_left.emit();
    }

    void unbind()
    {
        changed.disconnect();
        clear();
        slot.reset();
    }

    void refresh()
    {
        const auto &pv = slot->line;
        const auto title = i18n::format(i18n::tr("PV #%d"), pv.pvIndex);
        if (rank.get_text().raw() != title) {
            rank.set_text(title);
            gtk_accessible_update_property(GTK_ACCESSIBLE(gobj()),
                GTK_ACCESSIBLE_PROPERTY_LABEL, title.c_str(), -1);
        }
        score.set_text(analysis_display::evaluation(pv.score, pv.mateStep, pv.evalText));
        bar.set_fraction(std::clamp(pv.score, 0., 1.));
        depth.set_text("d" + std::to_string(pv.depth) +
                       (pv.selDepth > 0 ? "/" + std::to_string(pv.selDepth) : ""));
        nodes.set_text(pv.nodes ? "n" + analysis_display::compact(pv.nodes) : "—");
        depth.set_visible(!owner.compact_);
        nodes.set_visible(!owner.compact_);
        std::string chips, full = slot->shared + "  " + depth.get_text().raw();
        if (pv.nodes) full += "  " + i18n::tr("Nodes") + " " + std::to_string(pv.nodes);
        full += "\n";
        bool black = slot->first == Stone::Black;
        size_t index = 0;
        for (Coord c : pv.moves) {
            std::string move = coordStr(c, slot->size);
            if (index++ < 12)
                chips += (black ? "<span background='#272a30' foreground='#ffffff'> "
                                : "<span background='#f7f7f7' foreground='#15171a'> ") +
                         move + " </span> ";
            full += (black ? "● " : "○ ") + move + "  ";
            black = !black;
        }
        if (index > 12) chips += "…";
        if (moves.get_label().raw() != chips) moves.set_markup(chips);
        if (pv.nodes) full += "\n" + i18n::tr("Reported nodes may include the entire search.");
        if (details.get_text().raw() != full) {
            set_tooltip_text(full);
            details.set_text(full);
            gtk_accessible_update_property(GTK_ACCESSIBLE(gobj()),
                GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, full.c_str(), -1);
        }
        if (owner.preview_ == this) preview();
    }
};

PVView::PVView()
{
    add_css_class("pv-view");
    set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    set_vexpand(true);
    view_.set_model(Gtk::NoSelection::create(store_));
    auto factory = Gtk::SignalListItemFactory::create();
    factory->signal_setup().connect([this](const Glib::RefPtr<Gtk::ListItem> &item) {
        item->set_child(*Gtk::make_managed<Row>(*this));
    });
    factory->signal_bind().connect([](const Glib::RefPtr<Gtk::ListItem> &item) {
        auto &row = dynamic_cast<Row &>(*item->get_child());
        row.slot = std::dynamic_pointer_cast<Slot>(item->get_item());
        row.changed = row.slot->changed.connect(sigc::mem_fun(row, &Row::refresh));
        row.refresh();
        if (row.hovering || row.has_focus()) row.preview();
    });
    factory->signal_unbind().connect([](const Glib::RefPtr<Gtk::ListItem> &item) {
        dynamic_cast<Row &>(*item->get_child()).unbind();
    });
    auto col = Gtk::ColumnViewColumn::create("", factory);
    col->set_expand(true);
    view_.append_column(col);
    set_child(view_);
}

PVView::~PVView()
{
    preview_ = nullptr;
    view_.set_model({});
}

void PVView::setCompact(bool compact)
{
    if (compact_ == compact) return;
    compact_ = compact;
    retranslate();
}

void PVView::retranslate()
{
    for (unsigned i = 0; i < store_->get_n_items(); ++i)
        store_->get_item(i)->changed.emit();
}

void PVView::update(const std::vector<PVLine> &lines, int size, Stone first)
{
    const auto ranks = analysis_display::ranks(lines);
    // GTK may defer unbinding a focused row until its next allocation.
    // Position resets must revoke its board preview synchronously.
    if (preview_) {
        const int active = preview_->slot->line.pvIndex;
        bool present = false;
        for (const auto &[_, slots] : ranks)
            if (std::find(slots.begin(), slots.end(), active) != slots.end()) present = true;
        if (!present) preview_->clear();
    }
    unsigned pos = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        const auto &pv = lines[i];
        if (pv.moves.empty()) continue;
        const int id = pv.pvIndex > 0 ? pv.pvIndex : int(i + 1);
        // Engine slots are ordered but may have holes during a round.
        while (pos < store_->get_n_items() && store_->get_item(pos)->line.pvIndex < id)
            store_->remove(pos);
        auto slot = pos < store_->get_n_items() ? store_->get_item(pos) : nullptr;
        const bool insert = !slot || slot->line.pvIndex != id;
        if (insert) slot = Glib::make_refptr_for_instance<Slot>(new Slot);
        auto shared = analysis_display::rankLabel(ranks.at(pv.moves.front()), true);
        const auto &old = slot->line;
        if (!insert && old.moves == pv.moves && old.depth == pv.depth &&
            old.selDepth == pv.selDepth && old.nodes == pv.nodes && old.score == pv.score &&
            old.evalText == pv.evalText && old.mateStep == pv.mateStep &&
            slot->size == size && slot->first == first && slot->shared == shared) {
            ++pos;
            continue;
        }
        slot->line = pv;
        slot->line.pvIndex = id;
        slot->size = size;
        slot->first = first;
        slot->shared = std::move(shared);
        if (insert) store_->insert(pos, slot);
        else slot->changed.emit();
        ++pos;
    }
    if (pos < store_->get_n_items()) store_->splice(pos, store_->get_n_items() - pos, {});
}
