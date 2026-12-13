# Proposed widget hierarchy

```mermaid
flowchart TD
  App[RapfiApplication] --> W[MainWindow]
  W --> H[HeaderBar / menu files rule search navigation]
  W --> O[Overlay / transient notices]
  O --> L[Adaptive container]
  L --> P[Horizontal Paned]
  P --> B[Board column]
  B --> BO[Overlay / BoardView DrawingArea and controls]
  B --> S[Status / side rule move]
  P --> R[Analysis column or restore rail]
  R --> ES[EngineStatusView and persistent error Revealer]
  R --> M[FlowBox / search metrics]
  R --> A[Paned sections or narrow Stack]
  A --> G[WinGraphView DrawingArea]
  A --> PV[PVView / ScrolledWindow and ColumnView]
  A --> T[Tree Stack and switcher]
  T --> V[TreeNodeView / scrolled DrawingArea]
  T --> TB[TreeExplorer / scrolled ColumnView]
  L --> D[Log bar and drawer / right or spanning]
  D --> N[Revealer and tabbed BottomPanel]
  N --> ML[Move TextView]
  N --> EL[Engine gutter and TextView / Entry and completion Popover]
  H --> CP[Command palette Popover and SearchEntry]
  W -.-> X[Transient Settings / About / confirmation / board size / file dialogs]
```

The adaptive container allocates the drawer in one of two slots. Each widget has one owner. The composition root binds signals to existing actions and keeps dialogs transient.
