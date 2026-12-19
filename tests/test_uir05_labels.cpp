#include "vendor/doctest.h"
#include "ui/tree_labels.h"

TEST_CASE("UIR-05: line annotations retain nested forks and the first sibling")
{
    VariationTree tree;
    auto *fork = tree.root()->addChild({8, 8});
    auto *first = fork->addChild({6, 6});
    auto *alt = fork->addChild({6, 8});
    alt->addChild({7, 9});
    alt->addChild({7, 6});
    alt->addChild({6, 11});
    CHECK(tree_labels::line(*first, 2, 15).empty());
    CHECK(tree_labels::line(*fork, 1, 15) == "Fork · 2 lines");
    CHECK(tree_labels::line(*alt, 2, 15) == "Alternate to 2. G9 · Fork · 3 lines");
    CHECK(tree_labels::coordinate({21, 0}, 22) == "V22");
    CHECK(tree_labels::coordinate({0, 4}, 5) == "A1");
}
