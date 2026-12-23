# Shutdown and exit observation

```mermaid
flowchart TD
    A[Spawn child and register one wait] --> B[Running]
    B -->|Stop or reload| C[Block admission and settle search]
    C --> D[Deliver retained edits and request save if supported]
    D --> E[Queue END and drain both output pipes]
    E -->|Child exits| F[Collect wait result]
    C -->|Deadline| G[Report outstanding work and force exit]
    D -->|Deadline| G
    E -->|Deadline| G
    G --> F
    B -->|Unexpected exit| H[Collect wait result and finish buffered replies]
    H --> I[Finalize once for this child]
    F --> I
    I --> J[Publish outcome and complete pending stop callbacks]
```

The wait registered at spawn covers every branch. EOF alone cannot confirm
exit. A transport fault blocks admission and starts bounded cleanup.
[Delivery plan](../planning.md)
