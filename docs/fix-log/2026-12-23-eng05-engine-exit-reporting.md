# Report each engine exit once with its cause (2026-12-23)

**Status:** Active

**Related:** [ENG-05](../todo/ENG-05-engine-exit-reporting.md)

## Prompt

Report one outcome per engine process, saying whether it exited, crashed or
was terminated by the GUI.

## Root cause

`EngineProcess::fail` took stdout EOF or a write error as proof that the child
was gone. It called `stop()`, which force-killed the child and cancelled the
reads, then emitted a signal with no payload. The OS wait was registered only
for a user stop. So a child still cleaning up was killed, a reply already in
the pipe was lost, a descendant holding the pipes hid the exit, and the log
had no status to show.

## Fix

In `src/engine/engine_process.*`:

- One `Child` record per spawn holds the pipes, one timer, the completions and
  an `EngineExitInfo`. `wait_async` is registered at spawn and `stopAsync`
  joins it. A repeated `stopAsync` joins the completion list.
- EOF or a write error closes admission and gives the child two seconds. A
  line over 1 MiB still terminates it at once.
- After the wait, both streams are read to EOF, bounded at 500 ms. The exit is
  then reported once.
- `describe()` states the cause from the OS status, the I/O error and any
  forced stop. A forced stop that lost the race to a natural exit is not
  counted on POSIX. Windows reports termination as an exit code and cannot
  tell the two apart.
- `signal_process_died` still means unexpected loss only. `isRunning()` stays
  true until the exit is reported; `accepting()` says whether input is taken.
  `EngineController::isRunning()` now means `accepting()`, which is what its
  callers ask.
- An I/O error is emitted before the child is retired, so a reload from that
  log line joins this child. A review found that it otherwise left a death
  signal to kill the replacement engine. A test failed on that before the move.

In `src/engine/engine_session.cpp`:

- While a child is on its way out the session sends nothing, keeps a move it
  is still owed and does not replace or kill the child.
- An unexpected exit is logged before the crash is reported. A requested stop
  is logged only if it did not end with exit code 0.

Wire commands and protocol parsing are unchanged.

One difference from the instruction file: `stop()` does not finish a child
itself. It forces it and leaves the pending wait to report it and to run any
completions, so a `start()` over a stopping child no longer drops them.

## Verification

`tests/test_eng05_exit.cpp`, with new `session_peer` modes. Three behaviour
tests were run before the fix and all failed: the cleanup after a closed
stdout was killed, the reply after a failed write was lost, and a descendant
holding the pipes prevented any report. The other cases cover the new status
data, races, repeated stops, 100 reloads and deletion inside callbacks.

With the session guards removed, the cleanup-window tests failed.

The Release build passed all six ctest checks (377 unit and 180 UI cases).
The ENG and PROTO-04 cases also passed with
`RANLS_ENGINE_BACKEND=legacy`.

With ASan and UBSan, the unit and UI binaries ran in four shards each. No
sanitizer or leak report. The one failure is the PAL-01 limit of 5 ms per
query, which this change does not touch.

Real Rapfi 0.43 and 0.44 exited with code 0 when stopped at once, idle and
while searching, so a normal stop adds no log line. SIGTERM and SIGKILL sent
from outside were each reported.

Not verified: Windows, macOS, a real engine through the GUI window, and a
real engine that closes its pipes while still running.

Unchanged and left for [ENG-06](../todo/ENG-06-database-safe-shutdown.md): if
`END` cannot be queued because 1 MiB of input is waiting, the session kills the
child and completes the stop before the OS has reaped it. A reload can then
start the next engine first, and that exit status is never logged.
