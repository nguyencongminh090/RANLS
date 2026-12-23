# DOC-03 — Refresh agent configuration

**Status:** ✅ DONE — [audit entry](../audit/2026-12-log.md#2026-12-24--agent-configuration-review)
**Area:** `CLAUDE.md`, `AGENTS.md`, `.claude/rules/`, `.claude/commands/`, `.claude/skills/`
**Priority:** P2
**Source:** user request on 2026-12-24 (prompt audit, edits approved the same day)
**Design:** none — scoped directly
**Depends on / relates to:** DOC-02

## Problem

Project skills described code that had since been replaced, such as a blocking engine stop and a
full rebuild of the move table. Several rules also contradicted each other. Both can lead an agent
to undo a past fix or skip a process step.

## Scope (in order)

1. Correct stale facts in the project skills.
2. Replace pinned model versions with family names.
3. Settle the conflicts on Backlog work, release commits, staging, status lines and task size.

## Scope boundary

- Do not change application code, tests or build files.
- Do not edit `.agents/skills/implement-task`, `.agents/skills/sprint` or past log entries.

## Reasoning

Skills name symbols instead of source line numbers, because line numbers drift with each change.
Sending the release commit through a PR was rejected: every release so far went straight to `main`.

## Knowledge

`.claude/rules/tracking-files.md`, `.claude/skills/github`,
[development model](../audit/2026-08-30-github-project-management.md).

## Acceptance criteria

- Signals, types and files named in the changed skill text exist in `src/`.
- `CLAUDE.md`, the `github` skill and `/sprint` agree on how a release commit lands.
- No `git add -A` remains in `.claude/commands/`.
