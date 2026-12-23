# ENG-07 — Choose reply recovery by engine profile

**Status:** ✅ FIXED. Only checked Rapfi versions can end a wait with `ABOUT`, and unknown engines are never restarted. See the [fix-log](../fix-log/2026-12-23-eng07-engine-recovery-policy.md) for live results and what is unverified.
**Area:** `src/engine/engine_session.cpp`, `gomocup_profile.*`, `tests/test_proto11_session.cpp`, `docs/libgomo.md`
**Priority:** P2
**Source:** PROTO-11 exit review, 2026-12-23 (ENG-D)
**Design:** [Engine lifecycle](../../features/engine-lifecycle/planning.md)
**Depends on / relates to:** PROTO-11. Coordinate with PROTO-12 and ENG-08.
**Suggested tier:** [Model: Opus 5]

## Problem

The session recognizes Rapfi by string prefixes and relies on its handling
of ABOUT during search. Other peers may answer while still thinking. An
incorrect release can assign an old move to a new search.

## Scope (in order)

1. Describe verified peer behavior in a private recovery policy.
2. Select a conservative fallback when the profile or identity is ambiguous.
3. Preserve stale-reply accounting and document how raw searches share the policy.

## Scope boundary

- Keep the pinned libgomo sources and .ext grammar unchanged. PROTO-12 owns raw-command recognition and multi-move parsing.

## Reasoning

A parser profile can be shared by several engines. A profile name alone
cannot prove ordering. Existing stopped-search recovery also needs a
bounded option for peers known to be safe to replace.

## Knowledge

[Implementation guidance](../instruction/ENG-07-engine-recovery-policy.md) ·
[Slow engine replies](../audit/2026-12-log.md#2026-12-23--slow-engine-replies) ·
[Lifecycle review](../audit/2026-12-log.md#2026-12-23--engine-lifecycle-review)

## Acceptance criteria

- Verified Rapfi behavior survives delayed, ignored and stale ABOUT replies, including probes issued by users or extensions.
- An unknown peer answering ABOUT during search cannot release a queued play. A peer that never answers does not cause a restart loop.
- Replacement requires explicit eligibility, an established child, a stalled stopped search and no possible open database. No submitted move or mutation is replayed.
