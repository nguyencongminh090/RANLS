# Preserve database edits on stop, reload and window close (2026-12-23)

**Related:** [ENG-06](../todo/ENG-06-database-safe-shutdown.md)

## Root cause

Stopping cleared accepted edits that were waiting behind a search. The
two-second exit timer also covered any save. Rapfi 0.43 can drop commands
immediately after its move. Both tested versions can keep the old database
open when a switch fails, so sending a switch and the next edit together
could put the edit in the wrong file. Disabling the database through a
configuration update before saving could also lose earlier edits.

## Fix

The session stops taking work, drops view requests and preserves queued
edits with their positions and configuration. It stops the search, keeps
reading replies and suppresses late moves. For Rapfi, ordered ABOUT replies
establish when it can accept changes. The session saves before switching
databases and checks for errors before sending dependent edits. It never
replays a submitted edit. Repeated window closes wait for the same stop.

A Rapfi save report followed by an ordered reply is evidence the engine
processed the save. This provides no guarantee against a power failure.
The session reports unsent changes and unconfirmed saves, including peers
without a known save reply. Plain Gomocup profiles receive no automatic
Yixin commands. After END, both pipes drain until the child exits. If the
writer cannot accept END, the session requests immediate termination and
still waits for the OS exit before completing.

## Verification

Linux, GCC 15.2, Ninja. All six CTest checks passed, including 395 unit
cases and 181 UI cases. The sandbox prevented GTK from connecting to
Xvfb on the first run. The UI suite passed under Xvfb outside the sandbox
with an isolated home directory and the X11 backend.

The deterministic clock test checks the configured 750 ms stop timeout,
2 s ordinary exit, 10 s database allowance and 15 s outer deadline. A
pending database load can also delay STOP, so sessions with database work
allow up to 10 s to settle. Each step is capped by the time left. With
default budgets the subprocess fixture took 5,004 ms for a five-second save
and 15,000 ms when hung. The hung case produced one warning, one completion
and no move. A full 1 MiB input queue also completed only after the OS wait.

### Real engines

Each run started with disposable copies of a 59-record database. A controller
harness started analysis, queued a label, optionally changed the database,
then queued another label, a comment and a deletion. Elapsed milliseconds
from shutdown request to callback or replacement engine reaching Idle were
measured under load. These are individual runs.

| Rapfi | Stop | Reload | Switch | Failed switch | Disable in config and re-enable |
|---|---:|---:|---:|---:|---:|
| 0.43.02 | 56 | 70 | 96 | 64 | 107 |
| 0.44.01 | 44 | 50 | 63 | 470 | 910 |

A new process reopened each copy and queried both the root and the
annotated child. Stop, reload and disable/re-enable preserved both labels
and the comment and removed the deleted record. After a switch only the
first label reached the old file. After a failed switch to a directory
the old file kept its first label and original record, and the log named
all three unsent changes. No deadline tuning was needed for these copies.

Large production databases and native Windows and macOS behaviour remain
unverified. The repeated-close test used the controlled subprocess peer.
