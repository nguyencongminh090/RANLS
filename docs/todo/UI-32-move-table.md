# UI-32 — Modern current-line move table

**Status:** in review ([PR #90](https://github.com/nguyencongminh090/RANLS/pull/90))
**Size:** M

User request: the Table (Current Line) view looked classic.

- Flat list: no header dividers or button look, rounded rows, accent bar on the current row
  (replaces the `▶` text marker).
- Moves are stone-coloured pills. Colour comes from `BoardState`, because loaded positions need
  not alternate.
- Missing eval, nodes and depth are blank; fork and alternate notes are badges.
- Columns reserve width so analysis data does not shift the layout.

Not done: a win-rate bar. The stored eval is for the side to move after each move, so it flips
every ply; a bar needs a perspective decision first.

Test: `tests/test_uir05_tree.cpp`, "table stones follow the board, not ply parity".
