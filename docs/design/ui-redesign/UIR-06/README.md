# UIR-06 workspace review

Linux Release build under Xvfb, GTK Cairo at 1×. A temporary entry point linked against the application objects opened MainWindow with the bundled resources. It replayed H8 I9 I7 G9 H9 J8, undid three moves and played G7 H6. The live frames use pbrain-rapfi with two threads, 64 MiB hash, four lines, depth limit 100 and unlimited time. Search results vary between captures. The before side is UIR-05.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |

All captures show the drawer folded. The open drawer and the notice are covered by widget tests, not screenshots.

## Frame timing

Inconclusive. The method is the one in [UIR-05](../UIR-05/README.md), run in sequence on 2026-12-19 with screen blanking inhibited. A browser was in active use on the same desktop, and the load average rose from 0.65 to above 6. Both builds slowed in bursts. These figures neither clear UIR-06 nor establish a regression.

| Stage | Presented FPS | p95 interval ms | p95 paint ms | Estimated misses | Longest loop gap ms |
|---|---|---|---|---|---|
| Before, 4 PV | 60 / 59.93 / 58.63 | 17.5 / 17.52 / 17.67 | 10.39 / 10.13 / 11.54 | 0 / 2 / 39 | 22.27 / 22.27 / 35.31 |
| After, 4 PV | 52.6 / 52.83 / 58.37 | 33.61 / 33.37 / 20.2 | 15.12 / 18.32 / 12.52 | 223 / 214 / 51 | 62.12 / 113.75 / 28.86 |
| Before, 20 PV | 41.47 / 55.03 / 51.9 | 35.69 / 32.84 / 33.69 | 24 / 16.93 / 18.1 | 560 / 149 / 244 | 64.57 / 50.28 / 91.78 |
| After, 20 PV | 44.43 / 51.93 / 43.87 | 34.61 / 33.26 / 34.44 | 22.78 / 19.22 / 23.23 | 469 / 249 / 484 | 66.15 / 59.84 / 171.34 |

Two earlier attempts were discarded. One overlapped with compilation and the other stopped when the session locked. The comparison needs a repeat on an idle desktop.

## Checks

- [x] The folded bar shows five moves for the English fork and zero for new games in [Vietnamese Standard 5×5](vi5-narrow-off.png) and [Renju 22×22](vi22-narrow-off.png) with reduced motion.
- [x] AT-SPI in a private D-Bus session exposed both log counts, the analysis controls and the live candidate rows.
- [x] ./build.sh and RUN_TESTS=1 ./build.sh passed under Xvfb with X11. All six CTest targets passed, including architecture and 319 unit and 159 real GTK cases with zero skips.
- [x] A [5,002-line burst](../../../audit/2026-12-19-uir06-logs.md) now emits one text-buffer change on an initial load instead of 10,004.
- [x] The [MSYS2 UCRT64 application build](https://github.com/nguyencongminh090/RANLS/actions/runs/50504233990) passed before extension messages were added to the Engine Log.
- [ ] Presented FPS comparison on an idle desktop, with 4 and 20 lines. See above.
- [ ] Windows test targets remain blocked by [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md). Speech output and hardware input latency were not measured.

## Extension messages

Extension `toast(message)` previously used the persistent banner, as described in [PROTO-03](../../../todo/PROTO-03-open-protocol-extension.md). It now uses the three-second notice, limited to three lines, and writes the full message to the Engine Log. The user approved this on 2026-12-19. The captures and the MSYS2 build precede the log entry.
