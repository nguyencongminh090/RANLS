# ENG-04 — Drain both engine output pipes during shutdown

[Scope and acceptance criteria](../todo/ENG-04-drain-shutdown-pipes.md)

## Reproduce first

Extend the session peer with a mode that waits for END, writes and flushes
the requested streams, then creates a unique marker in the fixture directory.
Check every write and flush. A broken pipe must fail the test too. Include a
large unterminated line. For the simultaneous case use independent writers.
Assert the marker and exactly one completion with a generous outer watchdog.
Elapsed time alone cannot distinguish a successful shutdown from a kill.

## Change the read path

In `EngineProcess::stopAsync`, moving `pipes_` already invalidates the
identity check in `read`. Removing the cancel call alone leaves the bug.
Give each child an active, draining or closed read state. While draining,
read fixed-size chunks directly into discard buffers. Skip line assembly,
the normal line limit and protocol callbacks. Continue independently until
EOF on each stream or cleanup after exit. Recheck state after a synchronous
observer requests shutdown in the middle of a chunk.

Reject new input but let the worker finish accepted blocks including END.
Keep the timeout and wait tied to that child. Cancel its outstanding I/O
when retired, even if a descendant holds an output handle. Keep destructor
teardown synchronous and safe without a main loop.

## Verify

Run the new peer cases alongside the blocked and broken input tests, ENG-01
and ENG-03. Pump a main-context heartbeat during the flood. Repeat with a
reload and discard callbacks belonging to the first child.
