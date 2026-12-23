# Current sprint

## Sprint 28

**Goal:** Design the analysis workspace for a new game and live analysis

**Dates:** 2026-11-18 to — (open — no fixed end date set yet)

**Dependency graph**

- [UX-10](../todo/UX-10-analysis-workspace-design.md) covers main-window UI design. The baseline is UI-08, UI-23, and the collapsible panels from PR #66. Deliver two mockups and an interaction spec under `docs/design/`. Keep application code and engine behavior outside the scope. No defect investigation or pending design approval is required to draft the proposal. [Dispatch instructions](../instruction/UX-10-analysis-workspace-design.md)

| CODE | Summary | Depends on | Points | Status |
|---|---|---|---|---|
| DOC-03 | Refresh agent configuration | DOC-02 | — | ✅ Done ([PR #106](https://github.com/nguyencongminh090/RANLS/pull/106), `e35929a`). Added mid-sprint on user request. |
| ENG-08 | Show delayed engine replies and offer recovery actions | ENG-05, ENG-06, ENG-07 | — | ✅ Done ([PR #105](https://github.com/nguyencongminh090/RANLS/pull/105), `2960816`). Added mid-sprint on user request. |
| PROTO-14 | Clear the engine's board before its first move | PROTO-11, ENG-07 | — | ✅ Done ([PR #104](https://github.com/nguyencongminh090/RANLS/pull/104), `979a843`). Added mid-sprint on user request. |
| ENG-10 | Close the window on the first try without an engine | ENG-03, ENG-06 | — | ✅ Done ([PR #103](https://github.com/nguyencongminh090/RANLS/pull/103), `02cbd71`). Added mid-sprint on user request. |
| ENG-09 | Fix lost and misplaced database edits on stop | ENG-06, ENG-07 | — | ✅ Done ([PR #102](https://github.com/nguyencongminh090/RANLS/pull/102), `1ff5025`). Added mid-sprint on user request. |
| ENG-07 | Choose reply recovery by engine profile | PROTO-11 | — | ✅ Done ([PR #101](https://github.com/nguyencongminh090/RANLS/pull/101), `e8291c4`). Added mid-sprint on user request. |
| ENG-06 | Preserve pending database edits on stop and reload | ENG-04, ENG-05 | — | ✅ Done ([PR #100](https://github.com/nguyencongminh090/RANLS/pull/100), `8e7a0bc`). Added mid-sprint on user request. |
| ENG-05 | Report each engine exit once with its cause | ENG-04 | — | ✅ Done ([PR #99](https://github.com/nguyencongminh090/RANLS/pull/99), `42b6a5f`). Added mid-sprint on user request. |
| ENG-04 | Drain both engine output pipes during shutdown | PROTO-11 | — | ✅ Done ([PR #98](https://github.com/nguyencongminh090/RANLS/pull/98), `291a2c1`). Added mid-sprint on user request. |
| PROTO-11 | Integrate libgomo across the Gomocup engine session | PROTO-10 | — | ✅ Done ([PR #97](https://github.com/nguyencongminh090/RANLS/pull/97), `32e5b31`) |
| PROTO-10 | Use PyGomo's libgomo parser for engine output | PROTO-09 | — | ✅ Done ([PR #96](https://github.com/nguyencongminh090/RANLS/pull/96), `4730d18`) |
| UX-10 | Design the analysis workspace for a new game and live analysis | UI-08, UI-23, PR #66 (shipped baseline) | — | ✅ Done ([PR #72](https://github.com/nguyencongminh090/RANLS/pull/72), `349f2ea`) |
| UIR-01 | Unify GTK and Cairo theme roles | UX-10 | — | ✅ Done into feat/ui-redesign (open: standard Windows build via PORT-04, physical 60 FPS) |
| UIR-02 | Coordinate motion and reduced motion | UIR-01 | — | ✅ Done into feat/ui-redesign ([PR #75](https://github.com/nguyencongminh090/RANLS/pull/75), `cd51e4a`) |
| UIR-03 | Adapt the workspace and remember layout | UIR-02 | — | ✅ Done into feat/ui-redesign ([PR #76](https://github.com/nguyencongminh090/RANLS/pull/76), `ef11ee4`) |
| UIR-04 | Present engine states and live candidate lines | UIR-03 | — | ✅ Done into feat/ui-redesign ([PR #77](https://github.com/nguyencongminh090/RANLS/pull/77), `6bfaab0`) |
| UIR-05 | Keep the selected branch visible across views | UIR-04 | — | ✅ Done into feat/ui-redesign ([PR #78](https://github.com/nguyencongminh090/RANLS/pull/78), `e5096d4`) |
| UIR-06 | Integrate log drawers, console and notices | UIR-05 | — | ✅ Done into feat/ui-redesign ([PR #79](https://github.com/nguyencongminh090/RANLS/pull/79), `ddd880c`) |
| UIR-07 | Refresh settings, palette and dialogs | UIR-06 | — | ✅ Done into feat/ui-redesign ([PR #80](https://github.com/nguyencongminh090/RANLS/pull/80), `dfe8e3d`) |
| UIR-08 | Verify accessibility and live frame pacing | UIR-07 | — | ✅ Done into feat/ui-redesign ([PR #81](https://github.com/nguyencongminh090/RANLS/pull/81), `8437826`). Frame pacing verified in [RT-05](../todo/RT-05-live-frame-pacing.md) |
| UI-26 | Remove dark plates from board PV labels and restyle the board | UIR-04 | — | ✅ Done into feat/ui-redesign ([PR #82](https://github.com/nguyencongminh090/RANLS/pull/82), `6f08394`). Added mid-sprint on user request |
| UI-27 | Hide the board keyboard cursor until an arrow key is used | UIR-08 | — | ✅ Done into feat/ui-redesign ([PR #83](https://github.com/nguyencongminh090/RANLS/pull/83), `7bf6ab0`). Added mid-sprint on user request |
| UI-28 | Remove separator chains from UI text | UI-27 | — | ✅ Done into feat/ui-redesign ([PR #84](https://github.com/nguyencongminh090/RANLS/pull/84), `83b93e2`). Added mid-sprint on user request. |
| RT-05 | Restore sustained live frame pacing | UIR-08 | — | ✅ Done. Drawing fixes in [PR #85](https://github.com/nguyencongminh090/RANLS/pull/85), `dfd4d9f`, [PR #93](https://github.com/nguyencongminh090/RANLS/pull/93) and [PR #95](https://github.com/nguyencongminh090/RANLS/pull/95), `d2c51a8`. [Wayland checks](../design/rt-05/README.md#wayland-verification) verified 60 FPS at 4 and 20 lines on the quiet desktop. Live pacing gate cleared. Added mid-sprint on user request |
| UI-29 | Remove fade-in and fade-out of the analysis marks on the board | UIR-08 | — | ✅ Done into feat/ui-redesign ([PR #86](https://github.com/nguyencongminh090/RANLS/pull/86), `31f2439`). Added mid-sprint on user request. |
| NAME-02 | README title and RANLS logo files | NAME-01 | — | ✅ Done into feat/ui-redesign ([PR #87](https://github.com/nguyencongminh090/RANLS/pull/87), `c3fb2f2`). Added mid-sprint on user request. |
| UI-30 | Visual tree without move text, with curved edges | UIR-05 | — | ✅ Done into feat/ui-redesign ([PR #88](https://github.com/nguyencongminh090/RANLS/pull/88), `3e967d8`). Added mid-sprint on user request. |
| UI-31 | Polish the log bar and log drawer | UIR-06 | — | ✅ Done into feat/ui-redesign ([PR #89](https://github.com/nguyencongminh090/RANLS/pull/89), `877f7fe`). Added mid-sprint on user request. |
| UI-32 | Modern current-line move table | UIR-05 | — | ✅ Done into feat/ui-redesign ([PR #90](https://github.com/nguyencongminh090/RANLS/pull/90), `8cb81bb`). Added mid-sprint on user request. |
| NAME-03 | Use the ranls-minimal logo as the application icon | NAME-02 | — | ✅ Done into feat/ui-redesign ([PR #91](https://github.com/nguyencongminh090/RANLS/pull/91), `440b5d2`). Added mid-sprint on user request. |

On 2026-12-13 the approved workspace design entered implementation. UIR-01 starts the theme work on feat/ui-redesign. UIR-02 through UIR-08 follow in order.

Points have yet to be estimated.

Projects board sync for UX-10, UIR-02 through UIR-08, RT-05, ENG-06, ENG-07, ENG-08, ENG-09, ENG-10, PROTO-14 and DOC-03 is deferred to sprint close because the GitHub token lacks Projects access.

**Lessons carried in from Sprint 27**

- Rerun the build and ctest and review the visuals on the dispatched branch. For headless UI runs, use `xvfb-run` with `GDK_BACKEND=x11` and `WAYLAND_DISPLAY` unset.
- Write the instruction file before dispatch so the agent has the boundaries and verification criteria.

See [burndown](burndown.md) for progress and the [Sprint 27 archive](archive/sprint-27.md) for the previous sprint.
