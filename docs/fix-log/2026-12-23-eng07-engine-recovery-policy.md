# Choose reply recovery by verified engine behaviour (2026-12-23)

**Status:** Active
**Related:** [ENG-07](../todo/ENG-07-engine-recovery-policy.md), [decision](../audit/2026-12-log.md#2026-12-23--reply-recovery-by-verified-engine)

## Root cause

The session treated any line starting with `MESSAGE Rapfi ` or `name="Rapfi"`
as proof that `ABOUT` is never answered during a search. That was only checked
on some versions. An engine that behaves differently could end the wait early,
and its old move would then count as the reply to the next request. No engine
was seen doing this. Any other engine without a database was killed and
replaced when it stayed silent after a stop, although it could just be slow.

## Fix

`RecoveryPolicy` in `gomocup_profile.*` collects evidence for each child and
picks one of three strategies. The session keeps its single queue.

- 0.43.01, 0.43.02 and 0.44.01 can end a wait by answering a later `ABOUT`.
  This needs an accepted profile that uses the standard search.
- Every other engine is waited for. The log suggests `!engine reload`.
- Only the test peer that calls itself disposable is replaced.

A conflicting identity cannot be repaired until the engine is reloaded.
Questions from the console, `.ptc` files and profiles are counted, and a
profile command no longer accepts the answer to an older question.

The review before merging found two faults in the first version of this change.
Both have a test that passes with the previous session and failed here.

1. Stopping used the verified list as well. Another Rapfi version, a rejected
   profile or a profile with its own search encoder lost the edit after a
   database switch, and every stop reported an unconfirmed save. Stopping now
   needs only a consistent Rapfi identity, as in ENG-06.
2. The word "about" in a database comment counts as a question. On an engine
   outside the list, a profile command that sends `ABOUT` then waited forever.
   The session now asks again.

This adds one predicate to the instruction's plan, because it does not cover
shutdown. The open ENG-06 defects were left alone.

One case is slower than before. Outside the verified versions and profiles,
only a move ends a search. On 0.43.02 with a rejected profile, a raw `BEGIN`
that Rapfi refused made the next stop wait 10 s and report the queued label as
not sent. The previous session sent it and stopped in 0.06 s. Undo All followed
by an engine move sends the same `BEGIN`. The wait was kept, because an engine
that does answer during a search could drop the edits with no warning.

## Verification

Linux, GCC 15.2, Release. All six ctest checks pass, with 406 unit and 181 UI
cases. The unit cases also pass under the address, leak and undefined
behaviour sanitizers.

Four Rapfi builds ran from copies: 0.43.01, two builds of 0.43.02 and 0.44.01.

| Check | Result |
|---|---|
| `ABOUT` during a search, 60 stop races per build | Never answered before the move |
| 1,794 stops followed by a move with one winning reply, both backends | No wrong or missing move, no restart |
| 112 stops with queued edits, half across a database switch | All edits in the right file, no warning |
| 14 more stops on 0.43.02 across a switch, with a rejected profile | Same, apart from the profile error |

In half of the 1,794 stops the engine was frozen for up to 0.24 s, so that
`ABOUT` raced its late move. About a quarter used a raw `BEGIN` that Rapfi
rejects without a move. Before the first fault was fixed, 0.43.01 lost the edit
after the switch in 25 of 25 stops.

Not verified: Windows and macOS, other Rapfi versions, and engines other than
Rapfi, which were only simulated.
