# UIR-06 workspace review

Linux Release build under Xvfb, GTK Cairo at 1×. A temporary entry point linked against the application objects opened MainWindow with the bundled resources. It replayed H8 I9 I7 G9 H9 J8, undid three moves and played G7 H6. The live frames use pbrain-rapfi with two threads, 64 MiB hash, four lines, depth limit 100 and unlimited time. Search results vary between captures. The before side is UIR-05.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |

All captures show the drawer folded. The open drawer and the notice are covered by widget tests, not screenshots.

## Frame timing

No regression found. The method is the one in [UIR-05](../UIR-05/README.md): native Wayland, GTK GL renderer, 1280×800 on the 60 Hz panel, three 30-second windows per run. Each build ran twice per line count, in the order before, after, after, before, on 2026-12-20 with screen blanking inhibited, no builds running and the browser open but idle. The one-minute load average was 0.50 at the start and 2.9 to 4.4 while runs followed each other. The before build is UIR-05.

| Stage | Presented FPS | p95 interval ms | p95 paint ms | Estimated misses | Longest loop gap ms |
|---|---|---|---|---|---|
| Before, 4 PV, run 1 | 55.57 / 55.13 / 59.03 | 32.61 / 33.27 / 17.66 | 14.13 / 12.23 / 10.19 | 132 / 147 / 30 | 83.99 / 28.97 / 21.9 |
| After, 4 PV, run 2 | 59.73 / 59.23 / 58.37 | 17.43 / 17.59 / 17.98 | 10.82 / 11.04 / 11.29 | 7 / 24 / 49 | 28.15 / 27.34 / 25.35 |
| After, 4 PV, run 3 | 55.83 / 55.6 / 59.9 | 30.83 / 27.61 / 17.37 | 13.7 / 12.83 / 10.32 | 124 / 133 / 4 | 97.15 / 34.74 / 23.5 |
| Before, 4 PV, run 4 | 59.4 / 58.5 / 60 | 17.56 / 17.73 / 17.32 | 10.81 / 12.27 / 10.12 | 18 / 45 / 0 | 25.13 / 63.36 / 26.79 |
| Before, 20 PV, run 5 | 59.53 / 59.67 / 59.9 | 17.56 / 17.48 / 17.49 | 12.86 / 12.24 / 11.7 | 19 / 10 / 6 | 30.67 / 28.85 / 25.76 |
| After, 20 PV, run 6 | 59.77 / 59.93 / 59.83 | 17.51 / 17.49 / 17.45 | 12.72 / 12.71 / 13.71 | 10 / 4 / 6 | 29.25 / 25.37 / 28.49 |
| After, 20 PV, run 7 | 59.67 / 59.9 / 59.9 | 17.69 / 17.45 / 17.45 | 14.24 / 11.24 / 13.3 | 18 / 5 / 8 | 29.33 / 31.71 / 31.15 |
| Before, 20 PV, run 8 | 58.97 / 58.23 / 59.9 | 17.95 / 18.09 / 17.47 | 13.96 / 15.01 / 13.44 | 33 / 56 / 5 | 33.6 / 32.11 / 24.85 |

Mean presented FPS was 57.9 before and 58.1 after with 4 lines, and 59.4 and 59.8 with 20. Summed estimated misses were 372 and 341 with 4 lines, and 129 and 51 with 20. Both builds had slow 4-line windows, so those bursts are not attributable to this change. The longest single loop gap, 97 ms, was in an after run; one before run reached 84 ms. These runs do not exercise the open drawer or the notice.

An earlier attempt on 2026-12-19 was discarded as inconclusive because a browser was in active use.

## Capabilities

| Item | Evidence |
|---|---|
| Folded counts, drawer switching, focus on close | `tests/test_uir06_logs.cpp` |
| 5,000-line cap, eviction, clear, raw clipboard text, blank first row | `tests/test_uir06_logs.cpp`, `tests/test_engine_log_model.cpp`, `tests/test_ui05_gutter_clipboard.cpp` |
| Sticky scroll | `tests/test_ui10_engine_log_scroll_target.cpp`, `tests/test_ui10_sticky_scroll.cpp` |
| Completion, autocorrection, dispatch | `tests/test_cons01_command_autocomplete.cpp`, `tests/test_cons02_autocorrect_dispatch.cpp` |
| Custom commands and extension sinks | `tests/test_cons01_command_autocomplete.cpp`, `tests/test_proto03_protocol_extension.cpp` |
| Error dismissal, notice replacement, no notice focus target, Vietnamese, reduced motion | `tests/test_uir06_logs.cpp` |

Deviation: extension toasts changed from the persistent banner to the notice (see below). No new follow-up was filed; [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md) is already open.

## Checks

- [x] The folded bar shows five moves for the English fork and zero for new games in [Vietnamese Standard 5×5](vi5-narrow-off.png) and [Renju 22×22](vi22-narrow-off.png) with reduced motion.
- [x] AT-SPI in a private D-Bus session exposed both log counts, the analysis controls and the live candidate rows.
- [x] ./build.sh and RUN_TESTS=1 ./build.sh passed under Xvfb with X11. All six CTest targets passed, including architecture and 319 unit and 159 real GTK cases with zero skips.
- [x] A [5,002-line burst](../../../audit/2026-12-19-uir06-logs.md) now emits one text-buffer change on an initial load instead of 10,004.
- [x] The [MSYS2 UCRT64 application build](https://github.com/nguyencongminh090/RANLS/actions/runs/50513306432) passed at 6a63e94, which has the final source.
- [x] Presented FPS comparison on an idle desktop, with 4 and 20 lines. See above.
- [ ] Windows test targets remain blocked by [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md). Speech output and hardware input latency were not measured.

## Extension messages

Extension `toast(message)` previously used the persistent banner, as described in [PROTO-03](../../../todo/PROTO-03-open-protocol-extension.md). It now uses the three-second notice, limited to three lines, and writes the full message to the Engine Log. The user approved this on 2026-12-19. The captures precede the log entry.
