# UIR-01 — Unify GTK and Cairo theme roles

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UX-10 on feat/ui-redesign.

## Approach

Keep System reset and forced Light/Dark behavior. Extend bundled filled symbolic icons and preserve the CSS resource marker. One CSS role set for surfaces, dividers, accent, focus, pending, ready, warning, error and good/neutral/bad eval. Light and dark variants supply Cairo colors too. Refresh cached colors on theme changes. Use spacing 4/8/12/16/24, radii 4/8/12, flat panes and a single shadow for floating surfaces. Preserve desktop type, 0.85/1/1.15 em hierarchy, tabular figures and UI-23 monospace fallback.

## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

Fixed paint colors and separate GTK styles can disagree after theme changes. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

Tokens and theme bridge. Switch System/Light/Dark live, check CSS loading, icon recoloring, UI-23 fonts, graph and board contrast at 1×/2×.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-01. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Revert provider, CSS and paint bindings together.
