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
