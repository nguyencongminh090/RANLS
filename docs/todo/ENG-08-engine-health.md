# ENG-08 — Show delayed engine replies and offer recovery actions

**Status:** ✅ DONE. A bar above the workspace reports a late engine and offers the three actions. The [audit entry](../audit/2026-12-log.md#2026-12-24--reporting-a-late-engine) has the decisions and measurements. A reload that a stop or window close could not cancel was fixed on the way ([fix-log](../fix-log/2026-12-24-eng08-reload-outlives-stop.md)).
**Area:** `src/engine/engine_session.*`, `engine_controller.*`, `src/main_window.cpp`, UI translations and tests
**Priority:** P2
**Source:** PROTO-11 exit review, 2026-12-23 (ENG-E)
**Design:** [Engine lifecycle](../../features/engine-lifecycle/planning.md)
**Depends on / relates to:** After ENG-07. Use ENG-05 and ENG-06 for stop and reload.
**Suggested tier:** [Model: Opus 5]

## Problem

Repeated deadlines can leave a queue waiting indefinitely. A log message
suggests reload, but the user has no persistent indication of the affected
request or whether it is safe to interrupt database work.

## Scope (in order)

1. Track reply health separately from the controller lifecycle.
2. Bound probe frequency and surface the affected operation and elapsed wait.
3. Offer Continue waiting, Reload engine and Force stop with clear data-loss warnings.

## Scope boundary

- Keep GTK out of the engine layer. Preserve existing lifecycle states, automation and the bounded application shutdown path.

## Reasoning

A deadline measures elapsed time. Slow database loads and legitimate long
searches can keep a healthy process busy. A separate health signal allows
recovery without declaring a crash or releasing an untagged reply.

## Knowledge

[Implementation guidance](../instruction/ENG-08-engine-health.md) ·
[Slow engine replies](../audit/2026-12-log.md#2026-12-23--slow-engine-replies) ·
[Lifecycle review](../audit/2026-12-log.md#2026-12-23--engine-lifecycle-review)

## Acceptance criteria

- An overdue request progresses from Responsive to Delayed to Unresponsive without a false Crashed event. Unlimited analysis alone never triggers the warning.
- Recovery clears the warning. No stale timer updates a replacement child. Probe and log volume stay bounded over a long simulated stall.
- Waiting preserves state. Reload uses orderly shutdown. Force stop explains possible loss and requires deliberate confirmation when database work is at risk.
- Keyboard and translated UI tests cover the actions and dismissal on recovery.
