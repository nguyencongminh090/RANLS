# UI-30: unlabelled tree nodes and curved edges (2026-12-22)

**Request.** Hot fix for the Visual tree: stop displaying moves and smooth the edges.

**Change.** `TreeNodeView` draws nodes only, in fixed 32 px cells. Move, fork and "Selected" text is
no longer drawn; the label stays as the accessible name, and the Table page lists the current line.
Right-angle connectors are now Bezier curves. Off-line edges stay dashed, and current-line edges are
drawn last so siblings cannot cover them.

**Regression test.** `tests/test_uir05_tree.cpp`: column width stays 32 px and `hit()` at each node
centre returns that node. The deep-fork case creates more forks so it still scrolls sideways.
All 6 ctest suites pass.
