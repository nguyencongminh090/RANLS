# UIR-06 — Integrate log drawers, console and notices

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UIR-05 on feat/ui-redesign.

## Approach

Preserve move notation, sticky scroll, raw clipboard text, separate gutter, bounded log, clear, command history, suggestions, autocorrect, extension commands and dispatcher. Batch visible buffer changes in order. Show move count and retained errors even folded. Use nonmodal Overlay notices for confirmations of success. Keep actionable errors visible until dismissed or resolved.

## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

Folding the console can hide engine errors and disrupt scroll state. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

Drawer contents, console and notices. Check folded counts, switching, 5000-line default cap, copy, sticky scroll, clear, completion, custom commands and error dismissal.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-06. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Reinsert original BottomPanel in the existing drawer and retain inline failures.
