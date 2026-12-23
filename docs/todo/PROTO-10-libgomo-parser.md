# PROTO-10 — Use PyGomo's parser for engine output

**Status:** ✅ DONE ([PR #96](https://github.com/nguyencongminh090/RANLS/pull/96), `4730d18`). Both source configurations passed
all six CTest suites on Linux. See [verification](../fix-log/2026-12-23-proto10-libgomo.md).

**Area:** Engine, CMake and protocol tests

**Source:** User request on 2026-12-23

**Design:** [Parser integration](../../features/libgomo-parser/planning.md)

## Problem

YixinBoard maintains its own copy of the parsing logic already available in PyGomo.

## Scope

Replace the handwritten Gomocup parser with libgomo. Preserve Yixin extensions,
the public signals and the current engine lifecycle.

## Scope boundary

Leave command generation, game formats and GTK widgets unchanged.

## Reasoning

Consuming typed events lets YixinBoard share PyGomo's parsing behavior. Keeping
the stateful parts in the adapter preserves the existing MultiPV round rules.

## Knowledge

[Layering](../knowledge/principle-layering-dependency-rule.md) and
[PROTO-09](PROTO-09-stable-realtime-winrate.md) define the integration boundaries.

## Acceptance criteria

The application and tests build with the bundled source and a local PyGomo checkout.
Existing analysis tests pass. Cover mixed coordinates, malformed input, ranked
reports, speed and timing through `GomocupProtocol::parseLine`.
