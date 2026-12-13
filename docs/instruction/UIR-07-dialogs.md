# UIR-07 — Refresh settings, palette and dialogs

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UIR-06 on feat/ui-redesign.

## Approach

Preserve Engine, Time, Search, UI and Hotkeys pages, path chooser, .ptc, graph options, inline validation and UX-09 Apply of other fields with invalid path. Explain engine restart when applicable. Keep SearchEntry, recent items, fuzzy results and setting deep links. Restyle About, board size, translated confirmations and file flows including legacy load and .rdb save/open. Keep native chooser behavior.

## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

Translation and narrow layouts must retain settings and command access. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

Settings, palette and dialogs. Check Ctrl+K, recents, focus return, invalid paths, language refresh, confirmations, board size and branched archive round-trip.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-07. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Revert dialog presentation, keeping shell action registrations.
