# RT-05 — Restore sustained live frame pacing

## Approach

Continue from [session 6](../design/rt-05/README.md#session-6--2026-12-22)
and the [frame budget](../../features/ui-redesign/planning.md#migration-and-acceptance).
Follow the [task](../todo/RT-05-live-frame-pacing.md) in order.

1. Repeat the baseline with two engine threads, scale 1 and matched window and board
   sizes on a physical 60 Hz panel. Alternate control and candidate under the same
   compositor, display configuration and power profile.
2. Trace what GTK lays out and paints when new analysis arrives at twenty lines.
   Separate binding, layout, board drawing, tree and log work. Compare ticks,
   presentations and main-loop gaps on delivery and ordinary frames.
3. Reproduce a measured hot path with a failing regression before changing it.
   Repeat the same workloads and document the result in the session record.

## Boundaries — do not touch

Preserve engine I/O, search semantics, the 75 ms RT-01 cadence and immediate final
flush, keyboard inspection, user preferences and quiet panes.

## Pitfalls

A short paint can still miss the compositor deadline. Distinguish frame-clock
ticks from delivered frames. Check mapped popups and presentation feedback.
Exclude blanking, concurrent builds and incomplete windows. Xvfb can verify
widgets and layout only.

## Verification before marking this task done

Build and run unit, real GTK widget and architecture checks, including the regression,
final flush and keyboard focus. After a five-second warm-up, publish three 30-second
windows at four lines and at twenty lines with a 96-move branch. Report presented
FPS, missed refreshes, p95 interval and paint, and worst input probe gap. Keep RT-05
active and release gated until sustained 60 FPS at 16.7 ms per frame is verified.
