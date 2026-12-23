# Engine shutdown and recovery

As a player, I want to stop or reload an engine without a late reply changing
the board. If it exits unexpectedly, I want the log to tell me what happened.

As a database editor, I want accepted changes to reach the intended file
before the engine exits. If the engine stops answering, I want to see what
is pending and decide whether to wait or risk losing changes.

[Delivery plan](planning.md) · [Lifecycle diagram](diagram/shutdown.md)
