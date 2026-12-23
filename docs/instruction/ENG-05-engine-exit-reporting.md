# ENG-05 — Report each engine exit once with its cause

[Scope and acceptance criteria](../todo/ENG-05-engine-exit-reporting.md)

## Observe one child

Register one `wait_async` on successful spawn. Have `stopAsync` join that
wait. Keep a child identity, timer, pipe state and completion list together.
Guard owner lifetime separately. Retire the child before emitting callbacks
that might synchronously start another one.

Record an `EngineExitInfo` with shutdown intent, original I/O error if any,
forced-stop reason and optional OS exit code or signal. Read status only
after successful `wait_finish` and check which status is available. On wait
failure record the error and ensure cleanup without inventing a status.
A request to force exit alone does not establish which signal ended the child.

## Resolve races

On unexpected stdout EOF or write failure, close admission, remember the
fault and allow bounded cleanup before forcing termination. Stderr EOF alone
only retires that reader. If wait completes first, finish buffered reads
including the final partial line before publishing an unexpected exit.
Bound that drain against a descendant holding a pipe. Use ENG-04 discard
mode for intentional shutdown.

Route all outcomes through one guarded finalizer. Keep the legacy death
signal for unexpected loss if needed. The session must consume only one
notification path. Preserve Stopping → NotStarted for user shutdown, log
forced termination, and keep Crashed for unexpected loss even with code 0.

## Verify

Exercise both event orders, timeout racing natural exit, a simulated wait
failure, nonzero exit, and a signal-terminated test peer on Unix. Check
stderr-only EOF, delayed cleanup after stdout close and controller deletion
inside a completion. Repeat under ASan and UBSan.
