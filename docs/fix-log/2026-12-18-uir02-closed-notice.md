# Closed notices affect panel measurement (2026-12-18)

**Status:** ✅ FIXED
**Related:** UIR-02

## Prompt

During UIR-02 capture review, narrow live windows grew from 560 to 576 px
in Light and Dark. The graph and tree also shifted in the wide Off state.

## Root cause

The first notice fade implementation used a Gtk::Revealer with the native
transition disabled. Its child was closed and transparent, but the revealer
remained visible to GTK layout. The analysis column reserved space for it.

## Fix

In AnalysisPanel::paintBanner, hide the entire revealer at zero opacity once
the transition finishes. Keep the widget visible during entry and exit.
Disabling motion or unmapping applies the same final visibility immediately.

## Verification

The UIR-02 widget test checks visibility before opening, on opening, after
instant dismissal and at the end of an animated dismissal. See the
[workspace comparison](../design/ui-redesign/UIR-02/README.md) for geometry.

The Release rebuild and all six CTest targets passed under X11/Xvfb on
c2a727c. All five UIR-02 widget cases also passed at 2× scale.

The final narrow live window measured 926×560 in both themes. All six Off
captures matched the original pixels.
