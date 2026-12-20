# 2026-12-20 — UI-26 board visual language

**Status:** Active

## Prompt

User: "Improve on-board visualization as well (all components), make it professional."

## Scope

Every `BoardRenderer` layer, rendered offscreen at 1000, 800 and 520 px (15x15) and 420 px (22x22),
plus the live app with Rapfi. Geometry, hit-testing and the view model are unchanged.

## Findings

1. Four text treatments coexisted; database labels were close to unreadable on wood.
2. The heat glow was drawn over stones and tinted neighbours of a tagged cell.
3. Forbidden points and the engine's "lost" mark were both a red ringed cross, told apart by a tiny "x".
4. Stones were flat discs, PV ghosts too faint to follow, and grid lines blurred at fractional pixels.

## Reasoning

UX-07's channels stay: engine glow, outlined database diamond, variant ring, corner badges. Only the
forbidden mark changes shape, to the plain red cross of Renju diagrams. Live gradients per stone were
rejected on measured cost; clipping the glow around stones was rejected for the same reason.

## Knowledge

`docs/audit/2026-10-06-board-marks-ux-review.md`; skills `gtk-ui-design`, `systematic-debugging`.

## Decision

- The glow is its own layer (`drawSearchGlow`) under the stones.
- Shaded stones with a contact shadow, cached as sprites per cell size and scale factor. Ghost and
  hover stones share the same body, translucent.
- Last move: filled red dot, or a red number when move numbers are on.
- Pixel-aligned grid with a heavier frame; quieter coordinates; thinner crosshair.
- Database labels are hidden below 20 px cells, where the tooltip still has them.
