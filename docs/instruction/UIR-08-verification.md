# UIR-08 — Verify accessibility and live frame pacing

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UIR-07 on feat/ui-redesign.

## Approach

Preserve configured shortcuts and Ctrl+K. Local arrows explore board cells, graph samples and visual nodes, Enter activates via existing guards. Focus previews PV. Keep Escape search-stop routing and existing popup dismissal precedence. Give custom controls roles, translated names, current value and visible focus separate from selection. Announce state changes once, never every metric tick. Use existing i18n catalog and vi.tsv, live retranslation and mnemonic/tooltip checks. Test AA contrast in both themes, 4.5:1 for normal text and 3:1 for large text and meaningful graphics.

## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

Passing widget tests alone gives no assurance of accessible navigation or sustained live rendering. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

Cross-surface polish and measured performance work only. Run full manual matrix, keyboard and assistive technology walkthrough, contrast, HiDPI and frame measurements. Document unresolved risks.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-08. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Revert individual polish changes via the slice revert, preserve earlier working features and gate release on failed checks.
