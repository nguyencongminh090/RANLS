# Compact engine controls

The engine strip reserved space for actions that were unavailable. GTK hid
the button but still measured the padding on its FlowBoxChild. At narrow
widths the empty slots could push Auto onto a second line.

The strip now hides the whole slot. Below 360 logical pixels of content
width it also hides the action captions and reduces padding. The engine
state remains readable, and each button retains its translated name and
tooltip. Auto keeps its focus and pressed state across resizes.

The UIR-08 compact controls test checks the hidden slot, keyboard order,
accessible names, recovery actions and the Auto toggle. A Release build
was also checked under Xvfb in English and Vietnamese with the mock engine.
