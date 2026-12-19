# UIR-03 — Unmap the workspace before destroying its children

**Status:** ✅ FIXED

## Problem

Destroying a mapped window under Xvfb at 1920×1200 produced two GTK
critical messages from gtk_widget_queue_draw in the widget suite.
Whether a redraw ran depended on the pointer position.

## Cause and fix

The debugger traced unmap through the Gtk::ApplicationWindow base
destructor. By then the child C++ wrappers had been destroyed, yet GTK
could still emit pointer-leave signals that requested redraws. Hide a
mapped window in the MainWindow destructor while the children are alive.

## Verification

The [regression test](../../tests/test_uir03_workspace.cpp) connects an
unmap handler tracked by the root box. It failed before the fix and
passed afterward without relying on pointer position. The full widget
suite passed with G_DEBUG=fatal-criticals, X11, Cairo and a 1920×1200
Xvfb screen.
