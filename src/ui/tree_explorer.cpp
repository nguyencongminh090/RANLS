#include "tree_explorer.h"
#include "tree_labels.h"

#include "i18n/i18n.h"
#include "model/move_history.h"
#include "model/tree_row_highlight.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

static std::string formatNodes(int64_t n)
{
    if (n >= 1'000'000) return std::to_string(n / 1'000'000) + "." + std::to_string((n / 100'000) % 10) + "M";
    if (n >= 1'000)     return std::to_string(n / 1'000) + "." + std::to_string((n / 100) % 10) + "K";
    return std::to_string(n);
}

// ═════════════════════════════════════════════════════════════════════════════
TreeExplorer::TreeExplorer()
{
    add_css_class("tree-explorer");
    set_policy(Gtk::PolicyType::AUTOMATIC, Gtk::PolicyType::AUTOMATIC);
    set_vexpand(true);
    set_hexpand(true);

    store_ = Gio::ListStore<RowData>::create();
    // SingleSelection (not NoSelection) so ColumnView handles row activation for
    // us — clicking/keyboard-navigating a row fires signal_selection_changed,
    // which we translate into signal_node_selected below (UI-02).
    selection_ = Gtk::SingleSelection::create(store_);
    columnView_.set_model(selection_);

    // ── Column factories ────────────────────────────────────────────────────
    auto makeColumn = [this](const char *title,
                             const std::function<std::string(const Glib::RefPtr<RowData>&)> &getter,
                             float xalign, int widthChars, bool expand = false) {
        auto factory = Gtk::SignalListItemFactory::create();
        factory->signal_setup().connect([xalign, widthChars](const Glib::RefPtr<Gtk::ListItem> &item) {
            auto *label = Gtk::make_managed<Gtk::Label>();
            label->set_xalign(xalign);
            // Reserve room so columns don't shift when analysis fills in.
            label->set_width_chars(widthChars);
            item->set_child(*label);
        });
        factory->signal_bind().connect([getter](const Glib::RefPtr<Gtk::ListItem> &item) {
            auto *label = dynamic_cast<Gtk::Label*>(item->get_child());
            auto  row   = std::dynamic_pointer_cast<RowData>(item->get_item());
            if (label && row) {
                const auto text = getter(row);
                label->set_text(text);
                // Labels are recycled, so always set or clear the class.
                if (text == "-")
                    label->add_css_class("no-data");
                else
                    label->remove_css_class("no-data");
                // Highlight the row that matches the current game position
                // (UI-02: current-path highlight, parity with TreeNodeView).
                if (row->isCurrent)
                    label->add_css_class("current-row");
                else
                    label->remove_css_class("current-row");
            }
        });
        auto col = Gtk::ColumnViewColumn::create(title, factory);
        col->set_resizable(true);
        col->set_expand(expand);
        columnView_.append_column(col);
        columns_.push_back(col);
    };

    // The move number is right-aligned so digits line up past the current-row
    // marker; everything else starts under its header.
    makeColumn("", [](const Glib::RefPtr<RowData> &r) { return r->noStr; }, 1, 5);
    makeColumn("", [](const Glib::RefPtr<RowData> &r) { return r->moveStr; }, 0, 3);
    makeColumn("", [](const Glib::RefPtr<RowData> &r) { return r->evalStr; }, 0, 5);
    makeColumn("", [](const Glib::RefPtr<RowData> &r) { return r->nodesStr; }, 0, 6);
    makeColumn("", [](const Glib::RefPtr<RowData> &r) { return r->depthStr; }, 0, 3);
    makeColumn("", [](const Glib::RefPtr<RowData> &r) { return r->line; }, 0, -1, true);
    retranslate();

    // Selecting a row (click or keyboard) jumps to that position — same target
    // semantics as TreeNodeView::signal_node_clicked (UI-02).
    selection_->signal_selection_changed().connect(
        [this](guint, guint) {
            if (inUpdate_) return;  // Programmatic re-sync in update(), not a user click.
            auto row = std::dynamic_pointer_cast<RowData>(selection_->get_selected_item());
            if (row)
                signal_node_selected.emit(row->path);
        });

    // A direct scrollable child keeps column headers fixed on deep paths.
    set_child(columnView_);
    signal_map().connect(sigc::mem_fun(*this, &TreeExplorer::revealCurrent));
    signal_unmap().connect([this] {
        if (revealTick_) remove_tick_callback(revealTick_);
        revealTick_ = 0;
    });
}

void TreeExplorer::revealCurrent()
{
    if (!get_mapped() || !store_->get_n_items()) return;
    // The stack can map this page before ColumnView knows its scroll range.
    // Wait for one allocation. An idle callback can precede that allocation.
    if (revealTick_) remove_tick_callback(revealTick_);
    revealTick_ = add_tick_callback([this, allocated = false](const auto &) mutable {
        if (!allocated) {
            allocated = true;
            return true;
        }
        revealTick_ = 0;
        auto adj = get_vadjustment();
        adj->set_value(adj->get_upper());
        return false;
    });
}

// I18N-02: column titles follow the UI language.
void TreeExplorer::retranslate()
{
    const std::string titles[] = {i18n::tr("No."), i18n::tr("Move"), i18n::tr("Eval"), i18n::tr("Nodes"),
                                  i18n::tr("Depth"), i18n::tr("Line")};
    for (size_t i = 0; i < columns_.size() && i < std::size(titles); ++i)
        columns_[i]->set_title(titles[i]);
}

void TreeExplorer::update(const MoveHistory &history, const VariationTree &tree, int boardSize)
{
    const TreeNode *node = tree.root();
    const auto &moves = history.moves();
    int count = history.moveCount();

    std::vector<Coord> currentPath;

    // RT-04: build the new rows off to the side first, then diff them into
    // store_ in place instead of remove_all()+re-append every row. remove_all()
    // drops the store to zero items for an instant on every analysis tick
    // (this used to be called at ~10-15 Hz once RT-01's throttle tick fires),
    // which resets the ColumnView's scroll position/adjustment even though the
    // move list itself rarely changes. Diffing means only genuinely-changed
    // rows are replaced, so an unchanged view (structure and data both
    // unchanged) touches the store not at all.
    std::vector<Glib::RefPtr<RowData>> newRows;
    newRows.reserve(count);

    for (int i = 0; i < count; ++i) {
        Coord playedMove = moves[i];

        // Advance node if possible
        const TreeNode *nextNode = nullptr;
        if (node) {
            nextNode = node->findChild(playedMove);
        }
        node = nextNode;

        std::string noStr   = std::to_string(i + 1) + ".";
        std::string moveStr = tree_labels::coordinate(playedMove, boardSize);
        std::string evalStr = "-";
        std::string nodesStr = "-";
        std::string depthStr = "-";

        if (node) {
            // RDB-03: TreeNode::eval now defaults to NaN for an unanalysed node
            // (was 0.0). Keep the dash for those instead of printing "nan".
            if (!std::isnan(node->eval)) {
                std::ostringstream evStr;
                evStr << std::fixed << std::setprecision(2) << node->eval;
                evalStr = evStr.str();
            }

            if (node->nodes > 0)
                nodesStr = formatNodes(node->nodes);
            if (node->depth > 0)
                depthStr = std::to_string(node->depth);
        }

        currentPath.push_back(playedMove);

        bool isCurrent = isCurrentHistoryRow(i, count);

        newRows.push_back(RowData::create(
            isCurrent ? "▶ " + noStr : noStr,
            moveStr,
            evalStr,
            nodesStr,
            depthStr,
            currentPath,
            isCurrent));
        if (node) newRows.back()->line = tree_labels::line(*node, i + 1, boardSize);
    }

    guint oldSize = store_->get_n_items();
    guint newSize = static_cast<guint>(newRows.size());
    guint common  = std::min(oldSize, newSize);

    const bool moved = oldSize != newSize ||
        (newSize && store_->get_item(newSize - 1)->path != currentPath);
    // SingleSelection can change synchronously during a splice.
    inUpdate_ = true;

    // Replace only rows whose data actually differs (e.g. eval/nodes/depth
    // refreshed for the last row on the path) — leaves untouched rows'
    // widgets/scroll position alone.
    for (guint i = 0; i < common; ++i) {
        auto existing = store_->get_item(i);
        const auto &fresh = newRows[i];
        bool same = existing
            && existing->line == fresh->line
            && existing->noStr == fresh->noStr
            && existing->moveStr == fresh->moveStr
            && existing->evalStr == fresh->evalStr
            && existing->nodesStr == fresh->nodesStr
            && existing->depthStr == fresh->depthStr
            && existing->path == fresh->path
            && existing->isCurrent == fresh->isCurrent;
        if (!same) {
            store_->splice(i, 1, {fresh});
        }
    }

    if (newSize > oldSize) {
        std::vector<Glib::RefPtr<RowData>> tail(newRows.begin() + common, newRows.end());
        store_->splice(oldSize, 0, tail);
    } else if (oldSize > newSize) {
        store_->splice(newSize, oldSize - newSize, {});
    }

    // Reflect the current position in the selection model too, without
    // re-emitting signal_node_selected (that would re-trigger gotoPath and
    // fight whatever caused this update in the first place).
    if (count > 0)
        selection_->set_selected(static_cast<guint>(count - 1));
    else
        selection_->unselect_all();
    inUpdate_ = false;

    if (moved) revealCurrent();
}
