# PROTO-12 — Track searches started by raw commands

**Status:** 🔲 OPEN (Backlog)
**Area:** `src/engine/engine_session.cpp` (`raw`), `tests/test_proto11_session.cpp`
**Priority:** P3
**Source:** PROTO-11 review against Rapfi 0.43.02 and 0.44.01, 2026-12-23
**Design:** none — scoped directly
**Depends on / relates to:** PROTO-11, PROTO-04

## Problem

`!send` recognises `BEGIN`, `TURN`, `BOARD`, `YXNBEST`, `YXANALZ` and
`SWAP2BOARD` as searches. Other commands start one too. The session then
believes that the engine is idle. Rapfi drops the next request while it
thinks, and the late move of the raw search can answer a later one.

Each command below followed a `YXBOARD` block with a depth limit of 6.

| Command | 0.43.02 | 0.44.01 |
|---|---|---|
| `YXBALANCEONE`, `YXSEARCHDEFEND` | Ends with a move | Ends with a move |
| `YXBALANCETWO` | Ends with two moves on one line | No move within 2.5 s |
| `YXPLAYSELF` | Ends with a move | No move within 2.5 s |
| `YXVCN` | No move | Ends with a move |

`YXOPPDIST` also starts a search in the 0.44 sources and was not run. The
application behaved the same way before PROTO-11.

## Scope (in order)

1. Decide how a raw search is recognised, for example by a list per engine
   version or by asking with `ABOUT` after every raw command.
2. Handle a final line with two moves.
3. Cover stop, play and a rejected command in the session tests.

## Scope boundary

- Do not add buttons or console commands for these searches.
- Do not change how application searches are sent.

## Reasoning

Adding every name to the list is not enough. An engine that rejects the
command never sends a move, so later commands would wait 30 seconds until the
session asks Rapfi for its state.

## Knowledge

[Slow engine replies](../audit/2026-12-log.md#2026-12-23--slow-engine-replies)

## Acceptance criteria

- A move that ends a raw search never places a stone or ends another search.
- A rejected raw command does not delay the next command noticeably.
