# UI-28 — Remove "A · B · C" separator chains from UI text

**Status:** ✅ DONE
**Area:** src/main_window.{h,cpp}, src/ui/, src/resources/lang/vi.tsv
**Priority:** P3
**Source:** user, with a screenshot of the status bar and log tabs — 2026-12-20
**Design:** none — scoped directly
**Depends on / relates to:** UI-23

## Problem

Separate facts are joined with a middle dot; the user finds this crude and machine-made.

## Acceptance criteria

- No UI string or catalog entry joins facts with a separator glyph.
- The caption shows one label per fact. All ctest suites pass.
