# RT-05 — the two drawing fixes on the real display · 2026-12-22

**Status:** Active
**Related:** RT-05

Adds the display measurement that [part 1](2026-12-20-rt05-board-background.md) and
[part 2](2026-12-20-rt05-overlay-cost.md) lacked. No new code fix.

**Measured** on the merged code, GL, 60 Hz panel, mean of three 30 s windows, before to
after: 56.0 to 60.0 FPS at four lines and 48.3 to 59.3 at twenty. On Vulkan, GTK's default
here, the fixed build gave 59.1 and 59.0. See [session 5](../design/rt-05/README.md#session-5--2026-12-22).

**Correction to part 2.** UI-29 removed the fades, so clipping fading marks no longer changes
what users see drawn or its cost. The code and its test stay for any mark with alpha below 1.

**Verification.** On the merged tree all 174 GTK cases passed under Xvfb with X11 forced, run as
three shards, and so did the other five CTest targets.

**Not met.** Sustained 60 FPS. The frames still over 12 ms are mostly those drawing the PV
preview. RT-05 stays open and still gates release.
