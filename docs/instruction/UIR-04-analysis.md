# UIR-04 — Present engine states and live candidate lines

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UIR-03 on feat/ui-redesign.

## Approach

Apply the [state and action matrix](../../features/ui-redesign/diagram/engine.md). Label process controls per UX-10, a deliberate partial reversal of UI-21 because play and stop have two meanings. Wrap Restart and mode into overflow if needed. Preserve dismissible crash details, inline launch failure and access to Settings. Suppress dash-only metrics until data exists. Preserve FlowBox wrapping and dynamic .ptc fields. Keep UI-08 quiet panes and graph axes.

Reuse a Gio::ListStore with ColumnView factories keyed by PV slot. Update bound values, disconnect on unbind, preserve hover and scroll, splice only changed membership. Show rank, signed mate or eval with percentage bar, depth/selective depth, reported nodes and side-marked continuation chips. Align search NPS above the rows with Depth, Nodes, Time, Eval and Best. Compact k/M/G with exact values on focus. Narrow mode moves secondary values to row details. Full PV accessible on focus or hover, with board preview and no move commit.

BoardView and BoardRenderer. Keep Cairo, shared drawing/hit geometry, wood, coordinates, numbers, last move, hover crosshair, tooltip, Renju and overline cues, database labels, overlay toggles and PROTO-09 updates. Add ranks beside reported tags. If roots coincide use leading rank plus count and expose all ranks on focus. Prioritize stones and legality, then best ring and tags. At small cells move long text to accessible detail. Use scale-aware strokes and Pango measurement. Place auxiliary controls outside playable cells in Overlay.

WinGraphView, series and bridge. Keep existing perspective modes, solid/dashed distinction, gaps, mate conversion, axes, click navigation and hover readout. Label perspective explicitly so Black's graph point and White's score can be compared. Mark current move with rule and dot. Never interpolate across missing moves.


## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

Two play buttons obscure the distinction between launching and searching. PV labels omit reported node counts. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

State strip, metrics, MultiPV, board ranks and graph. Test missing path, failed launch, crash, clean stop, retry, automatic modes, immediate final flush, PV 1/4/8/20, shared roots, hover reuse, gaps, mate and position reset.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-04. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Restore previous analysis widgets and matching board cues as a unit within the shell.
