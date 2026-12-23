# Full libgomo integration

[PROTO-11](../../docs/todo/PROTO-11-libgomo-integration.md) · [User stories](user_story.md) · [Session diagram](diagram/session.md)

## Evidence and boundaries

Compared RANLS `ef258eb` with the local PyGomo checkout at
[libgomo 151bf43](https://github.com/nguyencongminh090/libgomo/tree/151bf43f5719aecdb979005db12bcbd2416db648).
Upstream paths below refer to that revision. PROTO-10 links four translation
units. Its parser subset alone cannot run profiles, commands or transport.
The proposed scope covers the entire existing Gomocup/Yixin workflow.
GTP, KataGomo, new game rules and GUI redesign are separate work.

| RANLS today | Upstream evidence | Integration decision |
|---|---|---|
| CMake builds a private parser with an optional source override | CMakeLists.txt exports gomo::gomocup, profile, parse and transport dependencies with public C++23. Upstream requires CMake 3.25 and generates a synchronization header. | Pin an offline source snapshot including build inputs, license and profiles. Retain RANLS_LIBGOMO_SOURCE_DIR. Isolate the upstream CMake project and generated headers in a private build. Keep the GTK target on C++20. |
| EngineProcess owns GIO pipes, cancellation, exit and stderr | include/gomo/process/process_transport.hpp and CMakeLists.txt build ProcessTransport only with threads on UNIX. It drops or merges stderr and close can block. | Use one gomo::Transport implementation over GIO on all platforms. Keep OS process plumbing there. Let libgomo manage protocol reads, writes and completion. Test ProcessTransport separately as a Unix reference. |
| EngineController generates scripts and defers work during STOP | src/gomocup/gomocup_engine.cpp implements EnginePort, CommandPort, Busy and forced completion. stop() sends YXSTOP. | Move search, configuration and command scheduling behind one session. Preserve the observed stop behavior before removing the old queue. |
| GomocupProtocol combines INFO, MESSAGE and ranked PVs | include/gomo/profile/loader.hpp and apps/gomo-cli/examples/rapfi-v3.ext support request, frame, field and map. The sample declares eight PVs and detail level zero. | Derive a tested RANLS profile. Preserve SHOW_DETAIL 3 by default, explicit overrides and 20-line analysis on capable engines. Keep the parser's 99-row safety bound distinct from engine capabilities. |
| YXANALZ sends an allow-list after YXBOARD | apps/gomo-cli/wiring/gomocup_protocol.cpp builds this command in the CLI. rapfi.ext documents version differences. | Encode the list explicitly for compatible engines. Report unsupported analysis on incompatible engines. YXBLOCK expresses exclusions. Never silently broaden the search. |
| parseRealtime and parseDatabase decode Yixin messages | The bundled upstream examples lack complete mappings for these streams. The loader supports custom tags, typed captures and frames. | Add profile rules for simple records. Use a custom LineParser for variable paths, packed labels and text where needed. Retain original coordinate notation until board-aware conversion. |
| ProtocolExtension handles .ptc and CommandDispatcher writes database commands | include/gomo/core/command_port.hpp supports command lines, blocks and None, Search or Until completion. | Keep .ptc v1 semantics through a compatibility translator. Route database, console and extension traffic through the same writer. Keep file I/O and user-facing diagnostics in RANLS. |

## Decisions for the migration

1. **Build and API.** Use an engine-private C++23 target with a C++20-facing
   interface. Build upstream separately with tests, CLI and examples disabled
   for packaging. Document CMake 3.25 and standard library support for
   std::expected. Avoid global changes to the parent's BUILD_TESTING and
   duplicate parser objects. Keep the license in installed packages.
2. **Ownership.** The application owns game rules, current position, search
   intent and display state. Libgomo owns wire grammar, request encoding,
   command matching and the active protocol operation. The GIO bridge owns
   spawn, arguments, working directory, pipes and reaping. Serialize writes,
   keep blocks intact and deliver callbacks on the GLib main context. Bound
   queues and keep pipe backpressure and shutdown waits off the UI thread.
3. **Compatibility.** Use the engine's selected profile and known capabilities.
   The two example files target different Rapfi versions. Preserve existing
   settings when no profile is selected. Load overrides into a temporary
   profile, reject unknown directives, invalid rules and name collisions with
   file and line diagnostics, and retain the last valid profile. Separate CLI
   directives from the library grammar. Keep PROTO-08 independent.
4. **Recovery.** A stopped BOARD search can be silent. A stopped YXNBEST
   can emit a final coordinate. A search identity cannot classify a late
   untagged wire reply after another search has started. Verify the actual
   stop verb and terminal condition per engine. Drain before reuse. If the
   peer cannot be synchronized within the configured deadline, close it,
   invalidate callbacks and recreate the session before resuming. Never
   auto-replay a database mutation or a move after uncertain delivery.
   *Changed by the live tests.* A late reply is no reason to replace an engine.
   See [slow engine replies](../../docs/audit/2026-12-log.md#2026-12-23--slow-engine-replies).
5. **Observability.** GomocupEngine drops lines without an active sink and
   replies to None commands. Observe raw lines at the transport boundary for
   banners, diagnostics and console output. Preserve INFO log filtering,
   line ordering and outbound logging. Use explicit completion for awaited
   replies. Deliver exit once even when idle. On fatal desync replace the
   session. Keep nonfatal errors visible.

## Sequence and rollback

Follow the [five implementation stages](../../docs/instruction/PROTO-11-libgomo-integration.md).
Start with recorded traces, then compare both implementations on identical
replays or independent mock children. Never attach two readers to one process.
Select the backend at session creation during migration. Switch the default
after parity is recorded. Revert the switch on a stale move, a lost database
reply, unbounded shutdown or a platform regression. Remove the legacy path
only after the supported builds and live tests pass. Preserve the last
working revision as the rollback point.

These are proposed implementation decisions for the backlog. Stop semantics,
profile coverage and platform behavior require the experiments in the task.
No engine behavior changes in this design.
