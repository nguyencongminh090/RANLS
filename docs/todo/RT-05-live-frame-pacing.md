# RT-05 — Restore sustained live frame pacing

**Status:** 🚧 IN PROGRESS (Sprint 28)
**Area:** GTK frame clock, board rendering, candidate rows, tree and log delivery
**Priority:** P2
**Source:** [UIR-08 frame measurements](../design/ui-redesign/UIR-08/README.md), 2026-12-20
**Design:** [Frame budget](../../features/ui-redesign/planning.md#migration-and-acceptance)
**Depends on / relates to:** RT-01, RT-03, RT-04, UIR-03, UIR-08

The [search label fix](../fix-log/2026-12-22-rt05-search-outlines.md)
reduces drawing work during both motion and live analysis delivery.
Keep release gated until the [physical measurements](../design/rt-05/README.md)
show sustained 60 FPS for both workloads.

## Problem

The physical 60 Hz test missed refreshes during live motion at four and
twenty candidate lines. The worst main-loop delays could also interrupt
keyboard and pointer responses. Both orders of the matched Xvfb stress
comparison showed a higher p95 tick-to-paint time in UIR-08. The physical
UIR-07 control and the matched historical UIR-02 versus UIR-03 controls
remain open. Keep release gated on a measured rerun.

## Scope (in order)

1. Repeat the baseline position, matched window and board, two engine
   threads and scale 1. Alternate control and candidate runs with the
   same compositor, power profile and display refresh rate. Exclude
   display blanking, concurrent builds and incomplete windows.
2. Correlate GTK ticks, paints, presentation feedback and long timer
   gaps. Separate board drawing, tree layout, PV binding and log flushes.
   Check scheduling and compositor stalls when paints fit the budget.
3. Add a regression before changing a confirmed hot path. Compare the
   same workloads before and after, including final search flush and
   keyboard focus behavior.

## Scope boundary

Preserve engine I/O, search semantics, RT-01's 75 ms cadence, immediate
final flush, keyboard inspection, user preferences and quiet panes.

## Reasoning

A missed refresh may follow a short GTK paint. Isolating scheduling and
presentation delays keeps optimization directed at the measured cause.

## Knowledge

See [UIR-03 timing](../design/ui-redesign/UIR-03/README.md#frame-timing)
and [the UIR-08 review](../design/ui-redesign/UIR-08/README.md#live-frame-timing).

## Acceptance criteria

After a five-second warm-up, publish three 30-second windows at four
lines and twenty lines with a 96-move branch. Report presented FPS,
missed refreshes, p95 interval and paint, and worst input probe gap.
Verify sustained 60 FPS at 16.7 ms per frame before removing the release
gate. Run real-widget and architecture checks with the regression.
