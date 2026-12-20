# UIR-08 — Focused Visual tree outlives its wrapper during teardown

**Status:** ✅ FIXED

## Problem

Destroying a mapped window while the Visual tree held focus aborted with
`gtk_widget_has_focus: assertion 'GTK_IS_WIDGET (widget)' failed` under
`G_DEBUG=fatal-criticals`. Found while reviewing the
[board and graph teardown fix](2026-12-19-uir08-keyboard.md#focus-teardown--2026-12-20).

The application does not reach this path today. `MainWindow` hides itself
before its children are destroyed ([UIR-03](2026-12-19-uir03-teardown.md)),
and a probe that hid the window first passed.

## Cause and fix

Same cause as the board and graph. GTK keeps the focused object and
notifies it on unmap, after the C++ wrappers have gone. The tree's focus
callback captured `this` without lifetime tracking. It now uses
`sigc::track_object` on the view and its drawing area.

A probe that focused a candidate row passed without hiding the window, so
those rows are unchanged. The engine readouts had the same fault, hidden
because they [could not take focus](2026-12-20-uir08-readouts.md).

## Verification

The [mounted teardown test](../../tests/test_uir08_keyboard.cpp) now also
focuses the tree. It aborted before the fix and passes afterward.
