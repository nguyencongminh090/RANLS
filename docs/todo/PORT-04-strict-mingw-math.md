# PORT-04 — Verify the strict C++20 Windows build of Cairo widgets

**Status:** 🔲 OPEN (Backlog)
**Area:** src/ui and Windows build verification
**Priority:** P2
**Source:** UIR-01 verification, 2026-12-13
**Design:** none — investigate separately
**Depends on / relates to:** PORT-03, UIR-01

## Problem

The Linux MinGW-w64 POSIX cross compiler reports “M_PI was not declared in this scope” in BoardRenderer's rounded rectangle. The unchanged source at 082898c fails the same syntax check. This is a cross-toolchain finding. Native MSYS2 behavior remains unverified.

## Scope (in order)

1. Reproduce on a native MSYS2 runner and record compiler, headers and flags.
2. Check the math header guard and all three users of M_PI in board_renderer.cpp, tree_node_view.cpp and win_graph_view.cpp. Keep a compile regression check before any fix.
3. Confirm the strict build and record a separate fix-log if a change is required.

## Scope boundary

Do not relax the project language standard or change painting geometry. No feature redesign in this task.

## Reasoning

CMake disables language extensions. MinGW-w64 13 math.h gates M_PI behind extensions or feature macros including _USE_MATH_DEFINES. The original and redesigned renderer both failed without this macro. Defining it in the temporary build let board_renderer.cpp compile. A global project flag deserves separate review.

## Knowledge

See [PORT-03](PORT-03-msvc-build-and-portable-test-harness.md), .claude/rules/bugfix.md and .agents/skills/systematic-debugging.

## Acceptance criteria

The standard Windows build compiles the three widgets without a local override, or the cross-only limitation is documented with native build evidence. Existing Linux tests remain green.
