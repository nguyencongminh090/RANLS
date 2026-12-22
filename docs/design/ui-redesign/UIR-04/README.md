# UIR-04 workspace review

Linux Release build under Xvfb, GTK Cairo at 1×. A temporary entry point linked against the application objects opened MainWindow with the bundled resources. It replayed H8 I9 I7 G9 H9 J8, undid three moves and played G7 H6. The live frames use pbrain-rapfi with two threads, 64 MiB hash, four lines, depth limit 100 and unlimited time. Search results vary between captures.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |


## Frame timing

Native Wayland with the GTK GL renderer requested, 1280×800 window on the 1920×1080 60 Hz panel at scale 1, i7-1165G7 with Iris Xe. The probe moved board hover each tick and alternated the leading line preview every six ticks. The stress case added 96 moves and returned to H6 before starting a 20-line search. Each case used at least five seconds of warm-up and three 30-second windows.

Presented FPS counts distinct nonzero compositor timestamps read five ticks later. Missed refreshes are estimated from presentation gaps rounded to multiples of 16.67 ms. Paint time runs from the GTK tick to after-paint. A 16 ms GLib timeout sampled main-loop stalls. This measures responsiveness indirectly and excludes hardware input latency.

| Stage | GTK ticks/s | Presented FPS | p95 interval ms | p95 paint ms | Estimated misses | Longest loop gap ms |
|---|---|---|---|---|---|---|
| Before, 4 PV | 57.17 / 57.77 / 57.43 | 57.17 / 57.77 / 57.43 | 22.6 / 18.25 / 18.17 | 10.78 / 11.29 / 10.94 | 85 / 67 / 77 | 27.99 / 27.54 / 25.61 |
| After, 4 PV | 57.53 / 58.1 / 58.13 | 57.53 / 58.1 / 58.13 | 20.2 / 17.91 / 17.89 | 11.95 / 11.68 / 11.01 | 74 / 56 / 56 | 29.39 / 26.49 / 27.47 |
| Before, 20 PV | 56.3 / 53.73 / 56.43 | 56.3 / 53.73 / 56.43 | 31.35 / 33.29 / 31.38 | 14.68 / 14.52 / 14.77 | 111 / 185 / 109 | 35.49 / 31.63 / 33.54 |
| After, 20 PV | 52.93 / 54.17 / 54.27 | 52.93 / 54.17 / 54.27 | 33.37 / 33.18 / 33.23 | 17.1 / 15.83 / 15.5 | 214 / 172 / 174 | 37.39 / 38.02 / 32.58 |

The first four-line baseline window came from the final 30 seconds of a run after moving to the 60 Hz panel. The remaining two came from a second run on that panel. Earlier windows on a 120 Hz display, spanning the switch between displays or overlapping build and test activity were excluded.

## Checks

- [x] The twelve frames on each side show the same H6 fork at all requested dimensions. Four live rows fit at 926×560. The compact view retains board ranks and moves secondary values into row detail. The default and wide views show rank and score on the board, plus reported nodes beside depth.
- [x] Real GTK tests cover missing path, failed process launch, retry, start, search, manual pause, position reset, crash and clean shutdown. Existing suites exercise automatic modes, RT-01 flush, mate conversion, gap handling, board legality and database collisions. The graph still draws faint dashed connectors across internal gaps. Missing moves have no synthesized values.
- [x] Slot counts 1, 4, 8 and 20, shared roots, keyboard focus, recycled previews and clearing the preview when data disappears. The existing UI-19 pixel test caught a missing wide tag during review. Compact labels now fit the cell and render above the ring.
- [x] Vietnamese with reduced motion on [Standard 5×5](after/vi5-narrow-off.png) and [Renju 22×22](after/vi22-narrow-off.png).
- [x] Both Release build commands and a second verbose CTest run passed under Xvfb and X11, including architecture, 317 unit and 155 widget tests with zero skips. The test binary reported its existing missing palette lexicon warning.
- [ ] The desktop accessibility bus failed to connect, so the rerun used GTK_A11Y=none. Screen reader behavior and hardware input latency remain unverified. Windows GUI tests remain blocked by [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md).
- [x] The [MSYS2 UCRT64 Release application](https://github.com/nguyencongminh090/RANLS/actions/runs/50495666130) built and returned its version.

## Performance investigation

Mean presented FPS rose from 57.5 to 57.9 with four lines and fell from 55.5 to 53.8 with 20. The stress case exceeded 16.7 ms at p95 for one window after the change. Every sampled tick in the reported windows had an active search and the requested line count.

A separate Release probe isolated BoardRenderer on a 633×633 Cairo ARGB32 surface with about 557 px of wood. It drew the five-stone fork with moving hover and fixed 50% labels, using 50 warm-up draws and 300 timed draws per run. These labels are only inputs to the drawing benchmark. All screenshots and presentation measurements above used real Rapfi output.

| Labels | Median CPU ms before | Median CPU ms after |
|---|---|---|
| 4 | 1.42 / 1.43 | 1.62 / 1.54 |
| 20 | 2.97 / 3.01 | 3.53 / 3.44 |

The second line of measured text on each ranked tag adds about 0.5 ms per draw at 20 lines. The probe excludes GTK composition, list binding and engine load. UIR-08 should profile repeated label layout and row updates under sustained load. The 60 FPS target remains open.
