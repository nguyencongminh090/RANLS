# PROTO-13 — Remove the legacy engine backend

**Status:** 🔲 OPEN (Backlog)
**Area:** `src/engine/engine_session.cpp`, `src/engine/gomocup_protocol.*`, `tests/test_proto11_session.cpp`, `docs/libgomo.md`
**Priority:** P3
**Source:** PROTO-11 step 5, 2026-12-23
**Design:** [Sequence and rollback](../../features/libgomo-integration/planning.md#sequence-and-rollback)
**Depends on / relates to:** PROTO-11, PORT-05

## Problem

`RANLS_ENGINE_BACKEND=legacy` keeps the old request generators and reply
handling as a way back. The managed session has only been tested on Linux, so
PROTO-11 could not remove them yet. Until then each protocol change needs work
in two places.

## Scope (in order)

1. Build and run the test suites and a live engine on Windows and macOS.
   Record engine start, stop, reload and shutdown.
2. Remove the switch, the old generators and the branches for them.
3. Keep the reference transcripts as tests of the remaining session.

## Scope boundary

- Do not remove the `.ptc` version 1 support.
- Do not change the default profile.

## Reasoning

The [recovery decision](../audit/2026-12-log.md#2026-12-23--slow-engine-replies)
keeps the switch until native platform checks pass. Removing it earlier would
leave Windows and macOS users without a way back.

## Knowledge

[Engine sessions](../libgomo.md#errors)

## Acceptance criteria

- Results from both platforms are recorded, including any gaps.
- The suites pass without the switch and no code reads the variable.
