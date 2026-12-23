# ENG-06 — Preserve pending database edits on stop and reload

[Scope and acceptance criteria](../todo/ENG-06-database-safe-shutdown.md)

## Preserve the target of each edit

Inspect `Session::enqueue`, `database` and `shutdown`. Distinguish edits,
save requests and required context changes from other Kind::Command entries.
Retain the position captured at admission. Preserve select, enable, disable
and configuration dependencies. If switching databases requires saving the
previous one, save it first. Coalesce only equivalent pending saves with no
intervening edit. Never replay an already submitted block.

## Sequence shutdown

1. Reject new work and discard pending searches and view queries. Keep the
   controller in Stopping. Stop any active search using its supported command.
2. Continue consuming protocol replies needed to settle outstanding work.
   Suppress gameplay and UI side effects. If a safe boundary cannot be
   established, report which work remains unsent.
3. Send retained work in order. Use a save acknowledgement only when the
   peer documents one. A queued write, flush or clean exit alone cannot
   confirm durable storage. Report failure or uncertainty accurately.
4. Send END and enter ENG-04 discard mode. Use ENG-05 for the exit outcome.
   A full or failed writer must lead to a visible failure and bounded cleanup.

## Measure the deadlines

Start one monotonic outer budget at shutdown request. Try the configured
stop timeout, 2 seconds for ordinary exit, 10 seconds for database work
and 15 seconds overall. Clamp each phase to the remaining budget. Verify
these starting values with a controlled clock, a real slow peer and copies
of databases on Rapfi 0.43.02 and 0.44.01. Record elapsed times, reopen the
copies to check edits and document any tuning or unsupported cases.
