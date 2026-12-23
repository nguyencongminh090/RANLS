# Engine lifecycle follow-ups to PROTO-11

[User stories](user_story.md) · [Shutdown sequence](diagram/shutdown.md)

| Review | Backlog | Priority | Outcome |
|---|---|---|---|
| ENG-A | [ENG-04](../../docs/todo/ENG-04-drain-shutdown-pipes.md) | P1 | Drain both engine output pipes during shutdown |
| ENG-B | [ENG-05](../../docs/todo/ENG-05-engine-exit-reporting.md) | P1 | Report each engine exit once with its cause |
| ENG-C | [ENG-06](../../docs/todo/ENG-06-database-safe-shutdown.md) | P1 | Preserve pending database edits on stop and reload |
| ENG-D | [ENG-07](../../docs/todo/ENG-07-engine-recovery-policy.md) | P2 | Choose reply recovery by engine profile |
| ENG-E | [ENG-08](../../docs/todo/ENG-08-engine-health.md) | P2 | Show delayed engine replies and offer recovery actions |

## Sequence

Deliver one bounded change per item. ENG-04 fixes the reproduced shutdown
failure first. ENG-05 supplies exit diagnostics for ENG-06. ENG-07 can proceed
independently and shares recovery rules with [PROTO-12](../../docs/todo/PROTO-12-raw-search-commands.md).
ENG-08 uses the preceding stop, reload and recovery paths. Keep the rollback
backend until [PROTO-13](../../docs/todo/PROTO-13-retire-legacy-backend.md).

## Decisions and measurements

Keep the existing process owner, session scheduler and pinned libgomo.
Separate the time allowed for a normal reply from the bounded time available
after an explicit shutdown request. While the session is settling edits, it
still consumes protocol replies. After END the process drains bytes only.

Measure the proposed shutdown budgets against disposable databases and
record actual save behavior per engine version. Validate health thresholds
with simulated time and live slow loads. Treat unverified peers conservatively.
Record native platform gaps separately from Linux results.
