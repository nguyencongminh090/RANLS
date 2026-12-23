# Managed Gomocup engine sessions (2026-12-23)

**Status:** Active

**Related:** [PROTO-11](../todo/PROTO-11-libgomo-integration.md) ·
[Migration and rollback](../libgomo.md)

## Prompt

Extend PROTO-10 from parsing selected replies to the whole engine session.

## Root cause

The controller had a separate queue for stopped analysis and allowed
immediate reuse after stopped play. Both live engines returned an untagged
coordinate after a stopped BOARD search. A late coordinate could therefore
play the wrong stone. Independently, GIO's async write on a full pipe could
block the main context. A trace of the 600,012-byte block in the new stall
test showed the caller waiting nearly ten seconds after only 65,536 bytes
fit in the pipe.

## Fix

- Packaged the unmodified libgomo build inputs from
  `151bf43f5719aecdb979005db12bcbd2416db648` and the two RANLS profiles.
  Only the private C++23 adapter and libgomo need C++23. GTK, the model,
  public controller headers and tests remain C++20.
- Built a session per controller and a GomocupEngine per child. EnginePort
  starts searches. CommandPort handles blocks and completion. The session
  owns the sole pending queue and drains both analysis and play stops.
  PROTO-04 now tests bounded recovery from a silent stopped play. The old
  immediate query assertion was unsafe on both real engines.
- Kept the GIO process owner. Each worker writes one complete block, with
  a 1 MiB admission limit. Reads, lifecycle callbacks and publication run
  on the main context. Separate stdout and stderr stay observable even
  with no active libgomo sink. Shutdown gives END two seconds to complete.
- Composed profile events and frames with the existing board-aware Yixin
  mapping and `.ptc` v1 actions. Moved database encoding behind the session.
  Labels address a cell on the parent. Comments and deletion append the
  child coordinate to the path. Rapfi reads the entire unquoted database
  filename, including spaces. Comments use quoted text.
- The managed session is the default. The original request generators are
  still available with `RANLS_ENGINE_BACKEND=legacy`. Full rollback point
  `ef258ebe9fd8ada0ed6e93037ee99fdf14dbd051` predates this integration.

## Verification

### Independent transcripts

Captured on the old controller in `0ba39cc` and replayed on independent
children with both backends. The [fixture](../../tests/test_proto11_session.cpp)
checks all 108 assertions on positions of size 9, 15 and 20. At size 15
the first move is column 14, row 0. The main exchanges below abbreviate
repeated configuration and show individual outbound and inbound lines.

```text
> YXSHOWINFO
> START 15
> INFO timeout_turn 1234
> INFO timeout_match 0
> INFO time_increment 0
> INFO max_depth 100
> INFO max_node 321
> INFO thread_num 2
> INFO hash_size 32768
> INFO SHOW_DETAIL 3
> INFO SHOW_DETAIL 1
> INFO rule 0
< OK
stderr diagnostic
> YXBOARD
> 0,14,1
> DONE
> YXNBEST 1
< MESSAGE REALTIME BEST 1,4
< INFO PV 0
< INFO NUMPV 1
< MESSAGE multipv 1 depth 6-8 n 112 v 9 pv 1,4
< INFO DEPTH 6
< INFO TOTALNODES 115
< INFO NODES 11
< INFO EVAL 10
< INFO WINRATE 0.61
< INFO BESTLINE 1,4 A1
< INFO PV DONE
< 1,4
```

The second analysis ends the same way after `YXANALZ`, `1,4`, `DONE`.
Both leave the board unchanged, flush once each, retain 11 visits versus
115 total nodes and score 0.61. Moves map to (4,1) and (0,14).
The following database query delivers REFRESH, one malformed-row error,
a packed VC label with text `win  in 4`, then DONE. A separate BOARD play
returns `3,2` and emits just (2,3). A profile-only `!estimate -0042`
sends `EVALUATE -42` and completes on `VALUE -42` with typed number -42.

The full suites also cover PROTO-03 to PROTO-07, PROTO-09, ENG-01,
RT-01 and UX-09. New cases cover blocked and broken pipes, UTF-8 paths,
fragmented CRLF, final partial lines, 2,001 separate stderr records,
startup cancellation, reload, malformed profiles, force while busy,
fatal and recoverable replies, interrupted frames, raw searches and
database recovery. The [console case](../../tests/test_proto11_console.cpp)
exercises profile help, typed replies, `.ptc` coexistence and a comment
through CommandDispatcher.

### Builds and engines

Linux, GCC 15.2. The real engines are Rapfi 0.43.02 and 0.44.01, run from
copies so that no original database was touched.

| Check | Result |
|---|---|
| Release build in an empty directory without network access | No warnings. All 350 unit cases, 180 UI cases and 4 small checks passed |
| Release build with `RANLS_LIBGOMO_SOURCE_DIR` on a clean export of `151bf43` | No warnings. All 350 unit cases, 180 UI cases and 4 small checks passed |
| Bundled libgomo against that export | Identical files |
| AddressSanitizer and UndefinedBehaviorSanitizer | No reports. All 350 unit cases passed with leak detection and all 180 UI cases without it |
| Installed program outside the source tree | Clicked through start, analyze, stop, play and analyze again with each engine. One engine process, no logged errors, and it ended with the app. The installed `rapfi.ext`, selected as a file, gave the same result |
| Installed program with `RANLS_ENGINE_BACKEND=legacy` | Same clicks and result with each engine. 521 of the 530 cases pass on this backend. The other nine check features that only the new session has |
| 16 real searches with 4 and 20 lines and `SHOW_DETAIL` 0–3 | Each ended idle with one final update and every line |
| 4 real stops followed by a move request | One stone each, never the late move. The engine confirmed the stop within 2 ms |
| 6 real runs of database edits, restricted analysis and the `gomocup` profile | Passed. 0.43.02 reports that it does not support restricted analysis |

In an earlier sanitizer run with eight processes at once, the slowest palette
search of PAL-01 took 5.6 ms and missed its 5 ms limit. Alone it takes 2.4 to
3.3 ms. PROTO-11 does not change that code.

The old console commands failed on both engines. `!database load` sent the path
in quotes and the engine looked for a file with quotes in its name.
`!database label` was rejected with "Coord is not valid or empty".

A later review found that reply deadlines killed slow engines. The
[separate entry](2026-12-23-proto11-reply-deadlines.md) covers that fix.

### Frame pacing

The first comparison showed 55.5 to 58.2 FPS at twenty lines against 59.2 to
60.0 on `main`. It was one run per build, one after the other. A repeat
alternated the builds on the same 60 Hz laptop panel, with the workload of
[RT-05](../design/rt-05/README.md), 31-second windows after a 5-second warm-up
and compositor feedback. The gap did not come back.

| Twenty lines | Presented FPS by window | Missed refreshes | Work p95 in ms |
|---|---|---:|---:|
| `main` at `ef258eb` | 59.56 / 59.90 / 59.84 | 22 | 8.06 / 8.16 / 8.15 |
| PROTO-11 | 59.79 / 59.85 / 59.93 | 13 | 8.49 / 8.22 / 8.08 |

Four lines were compared once, before the reply deadline fix. PROTO-11 reached
59.53 / 59.97 / 59.37 and `main` 59.73 / 59.73 / 57.63. Firefox was open during
the repeat, so it compares the two builds and does not replace the quiet desktop
check of RT-05.

### Not verified

- Windows and macOS. The legacy backend stays until they are checked, see
  [PROTO-13](../todo/PROTO-13-retire-legacy-backend.md).
- Peers other than Rapfi, apart from the mock engines.
