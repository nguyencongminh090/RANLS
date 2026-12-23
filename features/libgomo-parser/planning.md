# Engine output parsing

The requested replacement targets engine output. Players should see the same analysis,
board coordinates and database results when using a Yixin-compatible engine.

## Decisions

- Use PyGomo's libgomo Gomocup parser and token library. Build the unmodified parser
  subset as a private C++23 dependency. A source directory override supports testing an
  updated checkout. The GTK application and its tests stay on C++20.
- Keep the subprocess, outgoing commands and signal contracts in YixinBoard.
  `GomocupProtocol` combines typed events with the Yixin detail stream, retains
  selective depth and speed, and owns MultiPV rounds and per-position resets.
- Normalize labels against the active board before libgomo loses the distinction
  between numeric and alphabetic points. Preserve the original text for the log.

## Verification

Build both source configurations. Replay mixed reports, malformed lines and a real
Rapfi search through the public protocol interface. Run the headless and GTK suites.
All design choices for [PROTO-10](../../docs/todo/PROTO-10-libgomo-parser.md) are resolved.
