# ENG-07 — Choose reply recovery by engine profile

[Scope and acceptance criteria](../todo/ENG-07-engine-recovery-policy.md)

## Define policy in the adapter

Use a private C++ policy associated with the loaded profile and observed
peer identity. Keep peer identification and reply matching in the protocol
adapter. Reset evidence on reload and distinguish a fallback profile from
verified engine behavior. Do not infer safe ordering from a filename.

| Strategy | When to use it | Evidence required to proceed |
|---|---|---|
| WaitForTerminal | Unknown behavior | The outstanding operation's terminal reply |
| OrderedAboutProbe | Verified Rapfi behavior | Terminal or an unambiguous reply to a later probe |
| RestartAfterTimeout | Known replaceable peer | A fresh child after guarded stopped-search recovery |

## Protect the queue

Preserve the distinction between an expired database query and an outstanding
move. Keep one scheduler. Count potentially outstanding probes across request
boundaries, including manually sent ABOUT. A reply attributable to an older
probe cannot release newer work. Never treat progress output as proof of a
completed search. Preserve the slow-engine protections from PROTO-11.

Coordinate the list of replaceable fixtures with PROTO-04. Test a silent
started peer explicitly eligible for replacement and a visually identical
unknown peer that must wait. Document any changed fallback behavior.

## Verify

Replay the Rapfi 0.43.02 and 0.44.01 transcripts, test conflicting identity,
busy peers that answer probes, late replies across reload, rejected commands,
and database protection. Exercise managed and legacy paths while both exist.
Use the same recovery entry point for PROTO-12.
