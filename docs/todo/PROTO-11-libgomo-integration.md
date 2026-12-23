# PROTO-11 — Integrate libgomo across the Gomocup engine session

**Status:** ✅ DONE ([PR #97](https://github.com/nguyencongminh090/RANLS/pull/97), `32e5b31`). All suites passed on Linux with both
libgomo sources and under sanitizers. Searches, stops and database commands also
passed with real Rapfi 0.43.02 and 0.44.01. See the
[verification](../fix-log/2026-12-23-proto11-libgomo-session.md#verification).

**Open part of scope item 5:** the old request and reply code is still there. The
[plan](../../features/libgomo-integration/planning.md#sequence-and-rollback) removes it
only after the supported builds pass, and Windows and macOS have not been checked.
[PROTO-13](PROTO-13-retire-legacy-backend.md) tracks both.

**Area:** Engine, command dispatcher, application wiring, configuration, packaging and tests
**Priority:** P2
**Model:** Opus 5
**Source:** User request on 2026-12-23 to extend PROTO-10 to full libgomo integration
**Design:** [Plan and source comparison](../../features/libgomo-integration/planning.md)
**Depends on / relates to:** PROTO-10 complete, PROTO-03, PROTO-04, PROTO-07, PROTO-09, RT-01, RT-05

## Problem

RANLS currently uses libgomo for parsing selected replies. Adding an engine
command still involves separate request construction, reply matching and
process control in RANLS. Engine authors need a way to describe commands and
responses in a profile and run them through a single managed session.

## Scope (in order)

1. Capture reference behavior and package the pinned runtime for offline builds.
2. Put stdin, stdout, command completion and process lifecycle behind a private
   libgomo session with separate stderr diagnostics.
3. Move startup, configuration, position encoding, play, analysis and stop to
   the session. Cover supported variants of Rapfi and generic Gomocup.
4. Move Yixin streams, database operations, profile-defined commands and .ptc
   compatibility through the session. Keep existing application signals.
5. Verify parity, switch the default and remove duplicate protocol paths.

See the [execution guide](../instruction/PROTO-11-libgomo-integration.md).

## Scope boundary

Keep GameState, GTK presentation, game formats and saved settings compatible.
Exclude additional engine families, .ptc v2 design and unrelated UI changes.
Track changes needed in the separate libgomo repository explicitly before
depending on a newer revision.

## Reasoning

A single owner can serialize requests and match replies across rapid position
changes. Keeping two active writers can interleave commands. A direct switch
to ProcessTransport would lose separate stderr and leave Windows uncovered.
Use a GIO bridge and isolate libgomo types inside the engine layer.

## Knowledge

- [PROTO-10 audit](../audit/2026-12-log.md#2026-12-23--libgomo-parser)
- [Extension contract](PROTO-03-open-protocol-extension.md) and [stable PV rounds](PROTO-09-stable-realtime-winrate.md)
- [Layering](../knowledge/principle-layering-dependency-rule.md) and [session diagram](../../features/libgomo-integration/diagram/session.md)

## Acceptance criteria

- Clean offline and source-override builds run the same tests and install
  usable profiles and license files. Record Linux, Windows and macOS results
  separately, including any gaps. GTK and model headers expose no gomo types.
- A fixture profile adds a command, typed arguments, response and completion
  without recompilation. Invalid profiles leave the previous one usable.
  Existing .ptc, raw console, saved configuration and log tests pass.
- Trace comparisons cover startup, play, both analysis modes, all four detail
  levels, mixed PV streams, overlays, database read/write and custom replies.
  Preserve move orientation, row visits, total nodes, winrate and final flush.
- Mock engines reproduce late and silent stops, busy requests, malformed
  replies, pipe failure, crash and restart. No stale move, duplicate write,
  blocked UI, lost terminal event or child left running.
- Full RANLS suites, sanitizer runs and live Rapfi sessions at 4 and 20 PVs
  provide evidence before removing the legacy path. Compare against RT-05
  on the same display. Publish migration guidance and a rollback revision.
