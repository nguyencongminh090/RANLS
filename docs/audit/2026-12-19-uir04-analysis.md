# UIR-04 analysis presentation

**Status:** Active

## Scope

The process strip names the process actions separately from Analyze and
Stop analysis. It listens to ordered controller transitions. Starting
followed by NotStarted indicates a failed launch. The Paused label requires
a manual stop during a search followed by Idle on the same position.
Automatic restarts, crashes and position changes supersede that label.
The underlying engine has no pause or resume command.

## Reasoning

A single expanding ColumnView column keeps each row's focus, pointer
target, continuation and narrow detail together. The backing ListStore
uses the engine's slot numbers and filters empty lines. Matching slots
keep their objects. The factory disconnects each binding on unbind.
Reported nodes can be search-wide, so the detail explains that scope.
NPS appears only with search metrics.

The board groups ranks by root coordinate, shows the first rank with an
additional count, and retains all ranks in row detail and cell tooltips.
Existing overlay priorities and display switches still control tag visibility.
The graph labels Black and optional White explicitly. It preserves the
ANLZ-04 faint bridge convention for interior gaps. Missing samples have
no value or dot.

## Knowledge

See the [workspace plan](../../features/ui-redesign/planning.md),
[state matrix](../../features/ui-redesign/diagram/engine.md),
[UX-10](../design/UX-10-analysis-workspace-spec.md) and
[verification record](../design/ui-redesign/UIR-04/README.md).
