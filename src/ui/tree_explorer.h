#pragma once

#include "model/board_state.h"
#include "model/variation_tree.h"

#include <gtkmm.h>

/// Hierarchical tree explorer using Gtk::ColumnView.
/// Visualizes GameState::VariationTree with Move | Eval | Nodes | Depth | Line columns.
class TreeExplorer : public Gtk::ScrolledWindow {
public:
    TreeExplorer();

    /// Rebuild the view from the given move history and variation tree.
    void update(const class MoveHistory &history, const class VariationTree &tree, const BoardState &board);

    /// I18N-02: re-apply the column titles after a language change.
    void retranslate();

    /// Signal emitted when the user selects a row (sends the path to that node).
    sigc::signal<void(std::vector<Coord>)> signal_node_selected;

private:
    friend struct RanlsUir05Probe;
    void revealCurrent();
    // Data model for ColumnView.
    struct RowData : public Glib::Object {
        std::string         noStr, line;
        std::string         moveStr;
        std::string         evalStr;
        std::string         nodesStr;
        std::string         depthStr;
        std::vector<Coord>  path;      ///< Full path from root to this node.
        bool                isCurrent = false; ///< Is this row the current game position?
        Stone               stone = Stone::Empty; ///< Colour of the played stone.

        static Glib::RefPtr<RowData> create(
            const std::string &no, const std::string &move,
            const std::string &eval, const std::string &nodes,
            const std::string &depth, std::vector<Coord> path,
            bool isCurrent)
        {
            auto obj       = Glib::make_refptr_for_instance<RowData>(new RowData());
            obj->noStr     = no;
            obj->moveStr   = move;
            obj->evalStr   = eval;
            obj->nodesStr  = nodes;
            obj->depthStr  = depth;
            obj->path      = std::move(path);
            obj->isCurrent = isCurrent;
            return obj;
        }
    };

    Gtk::ColumnView                           columnView_;
    std::vector<Glib::RefPtr<Gtk::ColumnViewColumn>> columns_;  // I18N-02
    Glib::RefPtr<Gio::ListStore<RowData>>     store_;
    Glib::RefPtr<Gtk::SingleSelection>        selection_;

    guint revealTick_ = 0;
    /// Guards selection_->set_selected() calls made by update() itself (to
    /// reflect the current position) from being mistaken for a user click and
    /// re-emitted as signal_node_selected, which would re-trigger gotoPath.
    bool inUpdate_ = false;
};
