# 2026-12-23 — UIR-03 window test can fail on an overloaded machine

**Size:** S
**Expires:** sprint close
**Related:** `tests/test_uir03_workspace.cpp`, ENG-10

`settle()` waits a fixed 120 ms after each resize. If the machine is too busy to
handle the resize in that time, "restore split and drawer" fails at lines 42 and
63. This happened once during ENG-10, in a run that shared the processor with
two builds and 13 copies of the app. Two complete runs after it passed, and so
did two without the ENG-10 cases.

ENG-10 did not cause it. With the old close handler, pausing the test process
for 150 to 300 ms at a time made the same two lines fail.

Not fixed. Waiting until `narrow_` changes, with a long limit, would remove the
dependence on speed.
