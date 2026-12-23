# Drain engine output during shutdown (2026-12-23)

**Status:** Active

**Related:** [ENG-04](../todo/ENG-04-drain-shutdown-pipes.md)

## Prompt

Keep reading both engine output pipes after END so a child with queued work
can finish instead of being force-killed.

## Root cause

`EngineProcess::stopAsync` cancelled the reads and moved `pipes_` away, so
the pending read callbacks failed their `pipes != pipes_` check and never
read again. Both pipe handles stayed open with no consumer. A child that
filled either pipe blocked in `write` until the two-second kill.

## Fix

In `src/engine/engine_process.*`:

- `stopAsync` leaves the reads pending and marks the pipes as draining. Each
  pending read carries on as a chain that discards 8 KiB chunks. There is no
  line assembly, line limit or signal.
- A line observer can request shutdown in the middle of a chunk, when no
  read is pending. The drain starts from that point too.
- Drain reads run at `PRIORITY_DEFAULT_IDLE`, below GTK redraw.
- Exit, `stop()`, reload and destruction cancel the reads. `stop()` can now
  reach the pipes of a child that is still stopping.

The two-second grace period, search recovery and database ordering are
unchanged. The three read states of the instruction file are the `draining`
flag plus the read cancellable.

## Verification

`tests/test_eng04_drain.cpp` with two new `session_peer` modes. Before the
fix the completion marker was missing for stdout, stderr, both at once and
both observer cases. The ignore-END and reload or destroy cases passed
before and after, and guard the fallback.

Two temporary mutations were each caught: removing the restart after a
mid-chunk stop, and reading at default priority (30 heartbeat ticks where
the test requires more than 50).

After the fix, the four ENG-04 cases passed ten runs in a row, and the
Release build passed 354 unit cases, 180 UI cases and the four other ctest
checks.

A Debug build with ASan and UBSan ran the unit tests in four shards. 353 of
354 cases passed with no sanitizer report, ENG-04 included. The failure is
the PAL-01 limit of 5 ms per query, which that build also misses when the
case runs alone. It passes in Release and this change touches no palette code.

Not verified: a real Rapfi engine, Windows and macOS.
