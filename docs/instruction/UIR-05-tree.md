# UIR-05 — Keep the selected branch visible across views

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UIR-04 on feat/ui-redesign.

## Approach

Keep cached Cairo geometry for Visual (All Branches). Add move labels, dashed alternatives, fork count and double ring with selected text. Keep ColumnView and SingleSelection for Table (Current Line), add Line annotations, bold marker and reveal last row on entry. Use one current path. Block programmatic selection feedback. Scroll to selection on navigation, preserve manual scroll on unrelated analysis ticks.

## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

The chosen branch can scroll out of sight and its ring resembles its ancestors. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

Tree switcher and selection. Replay the story, compare both paths and graph marker, verify deep forks, keyboard navigation and no signal loop.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-05. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Restore Notebook and existing tree renderers.
