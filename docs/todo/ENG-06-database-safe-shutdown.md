# ENG-06 — Preserve pending database edits on stop and reload

**Status:** ✅ FIXED. Stop, reload and window close retain queued edits and report unconfirmed saves. See the [fix-log](../fix-log/2026-12-23-eng06-database-safe-shutdown.md) for test results, deadlines and reopened Rapfi copies.
**Area:** `src/engine/engine_session.cpp`, `engine_process.*`, session and close-request tests
**Priority:** P1
**Source:** PROTO-11 exit review, 2026-12-23 (ENG-C)
**Design:** [Engine lifecycle](../../features/engine-lifecycle/planning.md)
**Depends on / relates to:** After ENG-04 and ENG-05. Related to PROTO-11.
**Suggested tier:** [Model: Opus 5]

## Problem

Session shutdown clears the pending queue, including accepted edits waiting
behind a search. The current two-second grace period also covers database
saving. A slow save could be interrupted. Actual data loss on Rapfi has
not been established.

## Scope (in order)

1. Stop admission and distinguish pending edits from disposable view requests.
2. End the current search safely, dispatch retained work in order and request a save where supported.
3. Send END, apply bounded deadlines and report incomplete or unconfirmed work.

## Scope boundary

- Keep database formats and engine protocols unchanged. Never retry a submitted mutation or promise durability without evidence.

## Reasoning

A blanket queue clear can lose work. Replaying the queue can duplicate
edits or apply them to a different database. A single longer timeout
does not address either ordering problem.

## Knowledge

[Implementation guidance](../instruction/ENG-06-database-safe-shutdown.md) ·
[Slow engine replies](../audit/2026-12-log.md#2026-12-23--slow-engine-replies) ·
[Lifecycle review](../audit/2026-12-log.md#2026-12-23--engine-lifecycle-review)

## Acceptance criteria

- Queued label, comment and delete operations reach the intended database once, in order, before save and END. A rejected or unsent edit produces an explicit warning.
- A peer saving for five seconds completes under the proposed database budget. A hung peer reaches the outer deadline with one warning and one completion.
- Stop, window close and reload share the same sequence. Generic peers receive no Yixin commands. No late move reaches the board.
