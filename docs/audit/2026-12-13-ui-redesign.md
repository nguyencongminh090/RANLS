# 2026-12-13 — Analysis workspace approval

**Status:** Active

## Scope

The user approved all five [design choices](../../features/ui-redesign/planning.md) after the Linux [walkthrough](../../features/ui-redesign/baseline.md).

## Reasoning

Narrow windows show only two candidates in the light live capture. Adopt tabs there. Persist explicit layout choices separately from the settings schema, revising the session-only choice in the November 12 panel review. Keep the current engine lifecycle. Paused indicates a user-stopped search and Analyze starts anew. Label retained results after failure. Use search-wide speed because PVLine has no NPS.

## Knowledge

See [UX-10](../design/UX-10-analysis-workspace-spec.md), [UI-23](2026-11-11-ui23-typography.md), [November log](2026-11-log.md) and [layering](../knowledge/principle-layering-dependency-rule.md).

## Decision

Stage UIR-01 through UIR-08 separately on feat/ui-redesign. Use libgomo as a reference for distinguishing candidate fields from totals. No parser migration or new dependencies.
