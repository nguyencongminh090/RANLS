# UI-33 — Compact engine controls and icon tabs

**Status:** ✅ DONE
**Area:** `src/ui/engine_status.*`, `src/ui/analysis_panel.*`, `src/ui/section_tab.h`, `src/main_window.*`, `src/resources/`
**Priority:** P3
**Source:** UI work in the main checkout, filed on user request on 2026-12-24 after it was built
**Design:** none — scoped directly
**Depends on / relates to:** UIR-03, UIR-04, UIR-05, UIR-06, UIR-08, UI-31

## Problem

The engine strip reserved space for hidden buttons, so Auto could wrap onto a second row. The tree
switcher and log buttons used long text labels that take a lot of room in a narrow panel, and the
tree could not be folded on its own.

## Scope (in order)

1. Show the engine state as a coloured dot with text. Give each control an icon and a short caption,
   and hide all captions together when the strip is too narrow.
2. Replace the tree switcher and log buttons with icon tabs. Show the engine error count as a badge.
3. Let the tree fold, and save that choice with the layout.
4. Move the log tabs above the open drawer.

## Scope boundary

- Do not change engine behaviour or the protocol.
- Do not change the narrow window's separate Analysis and Tree pages.

## Reasoning

The strip reserves room for the longer "Analyzing" status while idle or paused, so the buttons stay
in place when analysis starts. Tooltips and accessible names keep the full wording when captions are
hidden.

## Knowledge

`.claude/rules/ui-design.md`, `.claude/skills/gtk-ui-design`.

## Acceptance criteria

- Hidden controls take no space, and the captions hide and return together.
- Starting or pausing analysis does not move the controls, in English or Vietnamese.
- Every icon-only control has a tooltip and an accessible name.
- The folded tree is restored on the next start.

Fix-log entries: [engine controls](../fix-log/2026-12-24-engine-controls.md),
[stable toolbar](../fix-log/2026-12-24-adaptive-engine-toolbar.md),
[symbolic tabs](../fix-log/2026-12-24-symbolic-tabs.md).
