# Proposed session ownership

```mermaid
flowchart TD
  GUI[GTK and console] --> C[EngineController and AnalysisCoordinator]
  C -->|intent and position| B[Private RANLS engine session]
  P[Rapfi profile and user extensions] --> B
  B -->|EnginePort and CommandPort| G[libgomo GomocupEngine]
  G <-->|one Transport per session| T[GIO subprocess bridge]
  T <-->|stdin and stdout| E[Engine process]
  T -->|stderr, raw log and exit| Q[Main context delivery]
  G -->|typed events| Q
  Q -->|session and search identity| A[RANLS analysis and database state]
  A -->|existing signals| C
```

Each stdout line enters the protocol engine once. The raw log observes the
stream independently of command completion. Stderr goes only to diagnostics.
A position change invalidates view updates from the old search. Its terminal
reply still belongs to the old session until drained or the process is closed.
