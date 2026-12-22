# UI-29: fades on the board (2026-12-21)

**Request.** Analysis marks faded in when they appeared and faded out when dropped. The user asked
for them to appear and disappear at once. This supersedes the fade part of PROTO-09.

**Change.** `SearchOverlayAnimator` only eases winrate numbers; the fade state and `dropFading` are
removed.

**Regression test.** The two `UI-29 animator:` cases in `tests/test_proto09_overlay_animator.cpp`.
All 6 ctest suites pass under Xvfb.
