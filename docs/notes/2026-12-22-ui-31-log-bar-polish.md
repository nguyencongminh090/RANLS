# 2026-12-22 — UI-31 log bar and drawer polish

**Size:** S
**Expires:** sprint close
**Related:** UI-31; `src/main_window.cpp`, `src/ui/bottom_panel.cpp`, `src/resources/style.css`

The log bar is now compact tabs with a marked selected tab, the command entry has 8 px margins,
and the gutter divider is hidden while the Engine Log is empty (checked in `test_uir06_logs.cpp`).
Kept on purpose: "(0 errors)" text (UX-10) and no empty-log placeholder (UI-08).
Trap: `.log-bar button:checked` outranks `button.log-errors`, hence the explicit error rule.
Seen, not changed: the Visual/Table tree switcher also has a weak selected state.
