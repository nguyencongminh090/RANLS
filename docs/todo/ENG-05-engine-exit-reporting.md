# ENG-05 — Report each engine exit once with its cause

**Status:** ✅ FIXED. Each child is waited for from spawn and reported once with its cause. See the [fix-log](../fix-log/2026-12-23-eng05-engine-exit-reporting.md) for tests and what is unverified.
**Area:** `src/engine/engine_process.*`, `engine_session.*`, `engine_controller.*`, engine lifecycle tests
**Priority:** P1
**Source:** PROTO-11 exit review, 2026-12-23 (ENG-B)
**Design:** [Engine lifecycle](../../features/engine-lifecycle/planning.md)
**Depends on / relates to:** After ENG-04. Preserve ENG-01 and ENG-03.
**Suggested tier:** [Model: Opus 5]

## Problem

The current failure path calls stop on stdout EOF or a write error and emits
a generic death signal. A child may still be cleaning up. The log cannot
explain whether the child exited, crashed or was terminated by the GUI.

## Scope (in order)

1. Observe the child from spawn through one asynchronous wait.
2. Preserve final output and collect the OS result and the GUI's reason for stopping.
3. Publish one outcome and retain current stop, crash and reload behavior.

## Scope boundary

- Keep platform-specific status handling inside EngineProcess. Leave wire commands and protocol parsing in the session.

## Reasoning

The OS wait establishes termination. EOF establishes that a stream ended.
Recording both allows cleanup time and preserves evidence when a transport
failure leads to a forced stop.

## Knowledge

[Implementation guidance](../instruction/ENG-05-engine-exit-reporting.md) ·
[Managed sessions](../fix-log/2026-12-23-proto11-libgomo-session.md) ·
[Lifecycle review](../audit/2026-12-log.md#2026-12-23--engine-lifecycle-review)

## Acceptance criteria

- Distinguish requested exit, unexpected exit with code 0 or nonzero, external termination where supported, timeout, transport failure and unavailable wait status.
- A child closing stdout before a short cleanup finishes that cleanup. A child that stays alive with unusable transport gets bounded recovery.
- A final move and partial last line are delivered once on unexpected exit. Intentional shutdown suppresses them.
- Repeated stop, 100 reloads and stale callbacks cause no duplicate transitions or lost completions.
