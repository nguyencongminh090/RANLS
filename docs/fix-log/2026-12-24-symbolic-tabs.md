# Symbolic icons in the tree and log tabs

The first build of the compact tabs showed a solid rectangle for Engine and
lost the horizontal lines in the numbered list. GTK rendered the fills of
the symbolic SVGs and dropped the strokes. The four icons now use filled
paths with explicit cutouts, following the other bundled toolbar icons.

With Vietnamese selected, opening the move log after two moves could display
`Nước đi …`. The label now requests its full width. Below 320 logical pixels
the log bar hides both captions and keeps the icons and any error badge.

The UIR-01 test checks ink and transparent pixels in both symbolic colors.
UIR-03 checks the selected label, UIR-05 checks the translated tree tabs and
UIR-06 exercises resizing with an error pending. The Release build was also
checked on Xvfb with light and dark themes.
