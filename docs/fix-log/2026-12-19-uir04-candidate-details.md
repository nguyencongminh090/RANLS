# UIR-04 reported PV nodes and preview refresh

## Scope

PVView previously omitted the engine's per-line node count. Its hover
callback read the current moves only on entry. A stationary pointer could
continue previewing the old moves after a search update.

## Reasoning

Refresh the bound slot's text, full line and active board preview together.
On removal, disconnect the binding and clear the active preview. Suppress
empty slots. Keep the controller's final flush and position reset unchanged.

## Knowledge

The [real-widget regressions](../../tests/test_ui07_pv_view_rows.cpp) cover
growth to twenty lines, shared roots, slot identity, exact nodes, mate
display, changed moves and clearing the live preview.
