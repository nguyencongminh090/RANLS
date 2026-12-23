# ENG-08 — Show delayed engine replies and offer recovery actions

[Scope and acceptance criteria](../todo/ENG-08-engine-health.md)

## Track the outstanding request

Keep health with the session, keyed to the child and current operation.
Use a monotonic clock. For requests with a reply deadline, try Delayed at
the first expiry and Unresponsive at the second if still outstanding.
Keep the existing query fallback. Exclude idle time and unlimited analysis.
Expose the operation, elapsed wait and database risk through the controller.
A matching completion or verified recovery clears the warning. Invalidate
old timers on operation change, stop, exit and reload.

Use ENG-07 to decide whether a probe is safe. Try exponential backoff capped
at a 30-second interval after the initial deadline. Keep one timer, bound
outstanding probe accounting and avoid an immediate re-probe loop. A cap
on retries must never discard evidence of older unanswered probes. Log
state changes once.

## Present recovery choices

Use a persistent, nonblocking indication. Continue waiting is the default
and preserves the queue. Reload uses ENG-06 and waits for exit before restart.
Force stop explains that unsaved edits may be lost. Recheck the child identity
and risk when the action runs, including after confirmation. Disable duplicate
actions during shutdown and dismiss obsolete prompts. Use existing translation
catalogs and accessible keyboard controls.

## Verify

Drive a fake clock through a long stall, partial progress, recovery and
replacement. Test the three actions with and without database risk, a reply
arriving while confirmation is open, window close and a clean restart. Check
that no action places a stale move or replays a mutation.
