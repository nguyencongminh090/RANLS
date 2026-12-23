# ENG-04 — Drain both engine output pipes during shutdown

**Status:** ✅ FIXED. Both pipes are read until the child exits. See the [fix-log](../fix-log/2026-12-23-eng04-drain-shutdown-pipes.md) for tests and what is unverified.
**Area:** `src/engine/engine_process.*`, `tests/mock_engine/session_peer.cpp`, `tests/test_proto11_session.cpp`
**Priority:** P1
**Source:** PROTO-11 exit review, 2026-12-23 (ENG-A)
**Design:** [Engine lifecycle](../../features/engine-lifecycle/planning.md)
**Depends on / relates to:** ENG-01, ENG-03, PROTO-11
**Suggested tier:** [Model: Sonnet 5]

## Problem

After END, a child that writes enough output can block until the GUI kills it.
The Linux review reproduced the failure on either pipe with a synthetic child.
The existing blocked-input test cannot detect it.

## Scope (in order)

1. Reproduce the full output pipe after END with a real subprocess.
2. Keep reading both streams while the child finishes queued work.
3. Retire the readers on exit and preserve the fallback for a stalled child.

## Scope boundary

- Keep the two-second grace period for this change. Leave search recovery and database ordering to the session.

## Reasoning

Cancelling reads leaves open pipes with no consumer. Closing them early can
break writes. A longer timeout cannot free pipe capacity.

## Knowledge

[Implementation guidance](../instruction/ENG-04-drain-shutdown-pipes.md) ·
[Managed sessions](../fix-log/2026-12-23-proto11-libgomo-session.md) ·
[Lifecycle review](../audit/2026-12-log.md#2026-12-23--engine-lifecycle-review)

## Acceptance criteria

- A peer reads END, writes at least 1 MiB to stdout, stderr or both concurrently, then creates a completion marker in each case. It exits without a forced stop.
- During shutdown the main loop remains responsive. No late move, PV, error signal from cancelled I/O or duplicate completion reaches the controller.
- A peer ignoring END still triggers bounded shutdown. Reload and destruction with pending reads and writes are safe.
