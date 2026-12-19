#pragma once

#include "i18n/i18n.h"
#include "model/variation_tree.h"

namespace tree_labels {

inline std::string coordinate(Coord c, int boardSize)
{
    if (!c.isValid(boardSize)) return "-";
    return std::string(1, 'A' + c.x) + std::to_string(boardSize - c.y);
}

inline std::string fork(const TreeNode &node)
{
    if (!node.hasBranches()) return {};
    return i18n::format(i18n::tr("Fork · %d lines"), int(node.children.size()));
}

inline std::string line(const TreeNode &node, int ply, int boardSize)
{
    std::string text;
    const auto *parent = node.parent;
    if (parent && parent->hasBranches() && parent->children.front().get() != &node) {
        auto first = coordinate(parent->children.front()->move, boardSize);
        text = i18n::format(i18n::tr("Alternate to %d. %s"), ply, first);
    }
    if (node.hasBranches()) {
        if (!text.empty()) text += " · ";
        text += fork(node);
    }
    return text;
}

} // namespace tree_labels
