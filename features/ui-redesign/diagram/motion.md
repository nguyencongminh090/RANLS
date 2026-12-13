# Motion catalogue

```mermaid
flowchart LR
  E[Input or snapshot] --> S[Commit state and accessible text immediately]
  S --> G{Mapped and motion allowed?}
  G -->|No| F[Snap and release callback]
  G -->|Yes| T[Retarget from current visual value]
  T --> P[Panel slide 180 in / 150 out]
  T --> V[View crossfade 150]
  T --> C[State cue 120]
  T --> B[Best ring 160]
  T --> A[Graph point 150]
  T --> M[Move or selection halo 120]
  T --> N[Notice 150 in / 120 out]
  P & V & C & B & A & M & N --> D[Paint on frame clock]
  D -->|Replaced| T
  D -->|Done or hidden or disabled| F
```

Durations in milliseconds. The [motion table](../planning.md#motion) specifies triggers, timing curves and cancellation.
