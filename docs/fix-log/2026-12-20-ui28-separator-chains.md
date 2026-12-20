# UI-28: separator chains in UI text (2026-12-20)

**Symptom.** The status bar and log tabs joined separate facts with a middle dot
(`Black to move · Rule: Standard Gomoku`, `Move Log · 0`), which the user found crude and
machine-made.

**Cause.** Display strings were concatenated with `" · "`; no design rule forbade it.

**Fix.** The caption is one label per fact; counts use `Move Log (0)`; accessible names and branch
labels use commas; the palette placeholder is `Search…` with the prefixes shown under the results.
Rule added in `.claude/rules/ui-design.md`.

**Regression test.** `UI-28: caption facts are separate labels` in `tests/test_uir06_logs.cpp`;
updated string checks in the UIR-03/05/06/08 tests. All 6 ctest suites pass.
