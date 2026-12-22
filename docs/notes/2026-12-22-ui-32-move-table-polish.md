# 2026-12-22 — Move table (TreeExplorer) visual polish

**Size:** S
**Expires:** sprint close
**Related:** UI-32; src/ui/tree_explorer.cpp, src/resources/style.css

Tighter rows, cells start under their headers, move number right-aligned, "-" placeholders
muted, `width_chars` reserved so columns don't shift when analysis arrives.
Trap: row height comes from `columnview cell` padding (theme default), not `row` padding.
