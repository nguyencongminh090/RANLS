# Display state, pending approval of Q1

```mermaid
stateDiagram-v2
  [*] --> Off
  Off --> Starting: configured start or Analyze
  Starting --> Idle: process started
  Starting --> Disconnected: returned to NotStarted after failed spawn
  Disconnected --> Starting: retry
  Crashed --> Starting: retry
  Idle --> Analyzing: controller starts search
  Analyzing --> Idle: finished or automatic stop
  Analyzing --> Paused: user stops analysis and controller becomes Idle
  Paused --> Idle: position changes
  Paused --> Analyzing: new search
  Idle --> Stopping: shutdown or reload
  Paused --> Stopping: shutdown or reload
  Analyzing --> Stopping: shutdown or reload
  Stopping --> Off: clean exit
  Idle --> Crashed: unexpected death
  Analyzing --> Crashed: unexpected death
  Paused --> Crashed: unexpected death
```

Observe controller transitions in order even if multiple notifications share one frame. Reload continues Off → Starting. A missing path opens Settings. Any actual Crashed event wins over UI intent. Clear local stop intent on the next transition, including automatic restart. Never derive failure from a timer, log substring or missing PV.

| Label and shape | Semantic color | Header primary or recovery | Process strip |
|---|---|---|---|
| Off · dashed circle | muted | Analyze | Start engine |
| Starting… · hourglass | pending | Starting… | busy |
| Idle · check | ready | Analyze | Stop engine, Restart |
| Analyzing · open arc | accent | Stop analysis, outlined Analyzing… | Stop engine, Restart |
| Paused · parallel bars | pending | Analyze again | Stop engine, Restart |
| Stopping… · square | muted | Stopping… | busy |
| Crashed · broken bolt | error | Analyze retries | Restart, Settings |
| Disconnected · broken link | warning | Analyze retries | Reconnect, Settings |

Use translated words alongside icons even in grayscale. Busy disables conflicting launch and shutdown controls. Keep existing Stop intervention available when Engine plays is armed. Analyze mode remains independently visible. Automatic starts follow the coordinator. There is no suspended engine or resumable search. See [planning](../planning.md).
