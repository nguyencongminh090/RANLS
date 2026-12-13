# UIR-02 — Coordinate motion and reduced motion

Read [planning](../../features/ui-redesign/planning.md), the [story](../../features/ui-redesign/user_story.md) and [UX-10](../design/UX-10-analysis-workspace-spec.md). Start from UIR-01 on feat/ui-redesign.

## Approach

UI-owned frame-clock helpers supplement Gtk::Revealer and Gtk::Stack. Use cubic ease-out for entry and cubic ease-in for exit. Commit content, sensitivity, focus and hit targets immediately. Keep at most two effects per view and drop decorative motion first.

| Trigger | Effect and duration | Reduced motion |
|---|---|---|
| Panel or log toggle | Reveal edge 180 ms out-curve, fold 150 ms in-curve | Allocate final size |
| Visual/Table or narrow page change | Crossfade 150 ms ease-out | Show target page |
| Engine transition | New icon emphasis fades down over 120 ms ease-out, label immediate | Static shape and word |
| Best coordinate changes | New ring settles over 160 ms ease-out, clear obsolete occupied marks immediately | Draw final ring |
| Graph sample arrives | Fade point halo 150 ms ease-out, value and line immediate | Paint sample |
| Current move or selection changes | New selection halo fades 120 ms ease-out | Final marker |
| Notice opens or closes | Opacity 150 ms ease-out / 120 ms ease-in | Instant visibility change |

Retarget from current visual progress on interruption. Do not queue transitions for every update. Honor gtk-enable-animations and the proposed Reduce motion override, including changes mid-flight. Snap, disconnect ticks and cancel owned timers on disable, unmap or disposal. Preserve BoardView's existing animator and occupied-cell cleanup. No extra model animation state.

## Boundaries — do not touch

Engine I/O, parser, model, game formats, existing shortcuts, search semantics and other slices. No new dependencies. Use catalog translations and preserve vi. File confirmed defects separately with regression and fix-log.

## Pitfalls

Independent ticks can outlive a view or ignore a preference change. Preserve RT-01 flush and UI-08 quiet panes. Keep GTK state local. See the approved motion and layout constraints.

## Verification before marking this task done

Motion helper and preference. Test interruption, disabled startup, mid-flight disable, repeated unmap/destruction and PROTO-09 occupied marks.

Build with ./build.sh and RUN_TESTS=1 ./build.sh under Xvfb with GDK_BACKEND=x11. Confirm unit, arch and real-widget execution. Follow the shared Every PR and Frame budget checks in planning.md, including MSYS2, live FPS and the 12-frame before/after matrix under docs/design/ui-redesign/UIR-02. Record unavailable checks explicitly. Update CHANGELOG, tracking and audit.

## Rollback

Restore current BoardView tick path and GTK defaults. Ignore unused preference.
