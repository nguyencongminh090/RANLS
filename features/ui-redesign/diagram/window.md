# Window layout states

Widths and heights are logical pixels. Re-evaluate on allocation, scaling and translation. Explicit panel choices survive automatic layout changes.

```mermaid
flowchart TD
  A[Allocate workspace] --> B{Width below 1000 or height below 700?}
  B -->|Yes| C[Narrow / square board and tabbed analysis]
  B -->|No| D{Width at least 1440 and height at least 850?}
  D -->|Yes| E[Wide / board and full analysis with expanded PV]
  D -->|No| F[Default / board and stacked analysis]
  C --> G{Analysis visible?}
  E --> G
  F --> G
  G -->|Yes| H[32 px log bar under analysis]
  G -->|No| I[28 px restore rail and full-width log bar]
  H <-->|View or Ctrl+K or rail| I
  H -->|Open log| J[Right drawer]
  I -->|Open log| K[Bottom drawer]
  J -->|Fold| H
  K -->|Fold| I
```

Move Log and Engine Log switch the open drawer in place. Changing analysis visibility moves the same drawer and preserves its tab and scroll.
