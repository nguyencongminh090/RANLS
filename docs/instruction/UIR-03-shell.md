# UIR-03 — Adapt the workspace and remember layout

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UIR-02 on feat/ui-redesign.

## Approach

Keep New, Open, Save, rules, size, Engine plays, Analyze mode, View, Help, Quit and first/undo/redo/last. Group icons and show configured accelerators in tooltips. F5 Analyze starts if necessary. Esc Stop analysis retains the coordinator's intervention behavior. Process controls remain distinct. Keep automatic mode indicators visible.

## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

Logs consume board height and hidden panes lack a visible restore control. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

Header, status, adaptive panels, persistence and log bar using existing BottomPanel content. Resize across thresholds repeatedly, reopen, try invalid sizes, restore hidden panels by menu and palette and verify vi focus order.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-03. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Restore two Paned layout and combined toggle. Leave UI preferences inert.
