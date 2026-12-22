#pragma once

#include "model/variation_tree.h"
#include "motion.h"

/// Visual tree graph. Geometry and paths are shared by drawing and navigation.
class TreeNodeView : public Gtk::ScrolledWindow {
public:
    TreeNodeView();
    void update(const TreeNode *root, const std::vector<Coord> &currentPath, int boardSize);
    void setReducedMotion(bool reduced) { clock_.setReduced(reduced); }

    sigc::signal<void(std::vector<Coord>)> signal_node_clicked;
    sigc::signal<void(std::vector<Coord>)> signal_node_hovered;

private:
    friend struct RanlsUir05Probe;
    struct NodeLayout {
        int col, row, parentIndex;
        bool onPath;
        std::vector<Coord> path;
        std::string label; // accessible name only, never drawn
    };

    void onDraw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height);
    void layoutTree(const TreeNode &node, int parentIndex, int boardSize);
    int hit(double x, double y) const;
    bool navigate(guint key, guint code, Gdk::ModifierType modifiers);
    void reveal(int index);
    void revealSelection();
    void focusNode(int index);

    Gtk::DrawingArea drawArea_;
    std::vector<NodeLayout> nodes_;
    std::vector<Coord> currentPath_;
    bool pendingReveal_ = false;
    int maxCol_ = 0, maxRow_ = 0;
    int hoverIndex_ = -1, selected_ = -1, cursor_ = -1;
    static constexpr int radius = 7, padding = 16;
    static constexpr int cellW_ = 2 * padding, cellH_ = 2 * padding;
    motion::Curve halo_;
    motion::Clock clock_;
};
