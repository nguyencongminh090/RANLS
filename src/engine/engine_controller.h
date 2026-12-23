#pragma once

#include "engine_process.h"
#include "engine_session.h"
#include "i_custom_command_source.h"
#include "protocol_extension.h"
#include "model/game_state.h"

#include <functional>
#include <memory>
#include <sigc++/sigc++.h>
#include <string>

/// High-level controller bridging GameState ↔ EngineProcess via IEngineProtocol.
class EngineController {
public:
    /// Explicit engine lifecycle state. Replaces the former started_/analyzing_
    /// bool pair (ENG-01) — reality has more than two states, and the bool pair
    /// could not honestly represent "failed to start", "crashed", "thinking",
    /// or "shutting down".
    enum class EngineState {
        NotStarted, ///< No process; either never started or a clean stop finished.
        Starting,   ///< Spawn requested; not yet confirmed usable.
        Idle,       ///< Process running, not currently analyzing.
        Analyzing,  ///< Process running and mid-search.
        Stopping,   ///< Shutdown requested; waiting for exit or grace-period timeout.
        Crashed,    ///< Process died unexpectedly while it was supposed to be running.
    };

    EngineController(GameState &gameState, EngineProcess &engine);
    ~EngineController();

    /// Start/restart the engine with current config. No-op if already
    /// starting/running. Does not transition to a running state if the
    /// underlying process fails to spawn (see EngineProcess::start()'s
    /// return value) — a visible error is emitted via signal_engine_output
    /// instead.
    void startEngine();

    /// Stop the engine process. Non-blocking: sends a graceful shutdown
    /// request, transitions to Stopping immediately, and completes
    /// asynchronously (force-killing the process if it doesn't exit within
    /// the grace period). `onComplete`, if given, runs exactly once when the
    /// transition back to NotStarted actually happens — including
    /// synchronously, if the engine was already not started.
    void stopEngine(std::function<void()> onComplete = nullptr);

    /// Stop then restart the engine. Asynchronous — restart happens only
    /// after the stop actually completes.
    void reloadEngine();

    /// Is the engine late to answer, for how long, and what would a forced stop
    /// cost? Independent of engineState(): a late engine has not crashed.
    EngineHealth health() const { return session_->health(); }
    sigc::signal<void()> signal_health_changed;

    /// Kill the engine now, without a save. Only while the overdue request
    /// `id` (EngineHealth::id) is still the one outstanding. Otherwise the
    /// engine has moved on, nothing happens and the result is false.
    bool forceStop(uint64_t id);

    /// Send the current board position and request analysis.
    void analyze();

    /// PROTO-07: send the current board position and start a `YXANALZ` search
    /// restricted to `moves` — an explicit allow-list of depth-0 root moves,
    /// one PV line per listed move. State bookkeeping is identical to
    /// analyze(): SearchIntent::Analysis, so the search's trailing best-move
    /// coordinate is discarded rather than played (ANLZ-06), and the existing
    /// INFO/REALTIME rendering path is reused unchanged. A search already in
    /// progress is stopped first (analyze() instead early-returns; this is a
    /// deliberate user-initiated command, and the session drain
    /// keeps the new block behind the aborted search's teardown). No client
    /// mirror of the whitelist is kept — it is one-shot engine-side.
    void analyzeMoves(const std::vector<Coord> &moves);

    /// UI-06: send the current board position and ask the engine to produce a
    /// single move for the side to move. No-op unless the engine is Idle. The
    /// engine's reply is delivered through signal_engine_move, exactly like a
    /// move made via analyze() completing — MainWindow plays it on the board.
    void requestEngineMove();

    /// Stop the current analysis.
    void stopAnalysis();

    /// Send all configuration commands (timeout, threads, hash, etc).
    void sendConfig();

    /// Request the engine to refresh database info for current position.
    void queryDatabase();
    /// Select, read or edit the engine's database at the current position.
    void database(DatabaseOperation operation, Coord target = {}, std::string text = {});
    /// Every line written to the engine, for the log.
    sigc::signal<void(const std::string &)> signal_line_sent;

    /// Send a raw command line to the engine.
    void sendRawCommand(const std::string &command);

    /// Run a command of the engine profile or the loaded `.ptc` file (PROTO-03)
    /// by name. No-op if the engine is not usable or neither defines it.
    void sendCustomCommand(const std::string &name, const std::vector<std::string> &args);

    /// Names of every command that the engine profile and the `.ptc` file
    /// define. Used by CommandDispatcher to register `!<name>` handlers.
    std::vector<std::string> customCommandNames() const;
    /// The help text of a profile command or the declared group of a `.ptc` one.
    std::string customCommandGroup(const std::string &name) const;

    /// PROTO-03: emitted when a matched `on_reply` action fires a sink.
    sigc::signal<void(const protoext::SinkAction &)> signal_custom_action;

    /// Signal for raw engine output (for logging). First string is group ("Message", "Coord", "Output", "Error").
    sigc::signal<void(std::string, std::string)> signal_engine_output;

    /// Signal when engine makes a move (returns coord).
    sigc::signal<void(Coord)> signal_engine_move;

    /// Signal for engine lifecycle state transitions. Emitted only on real
    /// transitions (never spuriously, e.g. stopping an engine that was never
    /// started does not emit).
    sigc::signal<void(EngineState)> signal_state_changed;

    /// Signal when a database entry is received.
    sigc::signal<void(const DatabaseEntry&)> signal_database_entry;

    /// Signal when a database query starts (clearing previous results).
    sigc::signal<void()> signal_database_refresh;
    
    /// Signal when a database refresh is done.
    sigc::signal<void()> signal_database_done;

    EngineState engineState() const { return state_; }

    /// True while a search is in progress. GameState (src/model/game_state.h)
    /// is the single owner of the underlying "analyzing" fact — it needs its
    /// own copy to guard position mutations without depending on the engine
    /// layer — so this reads through to gameState_.isAnalyzing() rather than
    /// keeping a second, independently-updated bool (ENG-01: that second copy
    /// was the "GameState mirrors analyzing_ separately" duplication).
    bool isAnalyzing() const { return gameState_.isAnalyzing(); }

    /// True once a process is confirmed usable (Starting/Idle/Analyzing) and
    /// not yet torn down. False for NotStarted and Crashed.
    bool isStarted() const
    {
        return state_ == EngineState::Starting || state_ == EngineState::Idle
            || state_ == EngineState::Analyzing || state_ == EngineState::Stopping;
    }

    /// ARCH-03: true while the engine process can take commands. Forwards to
    /// EngineProcess::accepting() so command/ handlers need not hold the raw
    /// process (distinct from isStarted(), which tracks the controller state).
    bool isRunning() const;

    /// ANLZ-07: true if the most recently completed analysis-intent
    /// (analyze()/YXNBEST) search produced the same result — best move +
    /// eval text, whatever EngineStatus/PVLine already carry — as the
    /// previous completed analysis-intent search on that exact position.
    /// MainWindow::scheduleAnalyzeModeRestart() uses this to skip re-arming
    /// a search that has already converged and would just repeat the same
    /// request/response forever. Always false until at least two
    /// analysis-intent searches have completed back to back on the same
    /// position (a first/only completion has nothing to compare against, so
    /// it is treated as "still new" — restart proceeds, matching ANLZ-01's
    /// guarantee that every newly-visited position gets analysed).
    bool analysisConverged() const { return lastAnalysisConverged_; }

private:
    void endSearch();
    void beginStop(std::function<void()> onComplete, bool force);
    void connectProtocolSignals();
    /// PROTO-03: (re)load the `.ptc` file named by EngineConfig on engine
    /// start/reload. Clears any prior table first. On any load failure the
    /// engine keeps running with only built-in and profile commands.
    void loadExtensionTable();
    void setState(EngineState next);
    /// True if commands may be sent to the process right now.
    bool isUsable() const;

    /// ANLZ-06: discriminates why the current/most-recent search was
    /// started, so the protocol's signal_move handler can tell a real
    /// requested move apart from an analysis search's completion coordinate.
    /// Both analyze() and requestEngineMove() transition through
    /// EngineState::Analyzing identically, so state_ alone cannot
    /// distinguish them.
    enum class SearchIntent { None, Analysis, Move };
    SearchIntent searchIntent_ = SearchIntent::None;

    /// ANLZ-07: the result (best move + eval text) of the most recently
    /// completed analysis-intent search, keyed to the position it ran on.
    /// No new engine query — this is exactly what GameState::pvLines()/
    /// engineStatus() already hold once signal_analysis has updated them,
    /// read at the moment the search's completion coordinate arrives.
    struct AnalysisResult {
        Coord       bestMove;
        std::string evalText;
        bool operator==(const AnalysisResult &other) const
        {
            return bestMove == other.bestMove && evalText == other.evalText;
        }
    };
    AnalysisResult captureAnalysisResult() const;

    bool                haveLastAnalysis_ = false;
    std::vector<Coord>  lastAnalysisPath_;
    AnalysisResult       lastAnalysisResult_;
    bool                lastAnalysisConverged_ = false;

    GameState     &gameState_;
    EngineProcess &engine_;
    std::unique_ptr<EngineSession> session_;
    IEngineProtocol *protocol_;
    sigc::connection boardChange_, sent_;

    /// PROTO-03: the `.ptc` commands and replies of the current session. Null
    /// unless a `.ptc` file has been loaded successfully.
    std::shared_ptr<protoext::ExtensionTable> extensionTable_;

    EngineState state_ = EngineState::NotStarted;

    // ── Async-shutdown lifetime safety ──────────────────────────────────────
    // stopEngine()'s completion runs on a callback that GLib may invoke long
    // after this call returns (Gio::Subprocess::wait_async / a grace-period
    // timeout — see EngineProcess::stopAsync()). If `this` is destroyed
    // before that fires (e.g. the engine was mid-stop when the window closed
    // through some path other than the wait-for-completion one in
    // MainWindow::onQuit()), invoking the callback would use a dangling
    // pointer. `lifetimeGuard_` is a presence marker: the callback holds only
    // a weak_ptr and checks `.expired()` before touching `this`; destroying
    // EngineController destroys the last shared_ptr to it, so the weak_ptr
    // reliably reports "gone" with no dangling access.
    std::shared_ptr<void> lifetimeGuard_ = std::make_shared<int>(0);

    // If stopEngine() is called again while already Stopping, its onComplete
    // is chained here instead of being fired early (firing early could let a
    // caller like onQuit() close/destroy `this` before the original async
    // stop has actually settled).
    std::function<void()> pendingStopComplete_;

    // Start again once the stop is complete? The latest request decides, so
    // closing the window during a reload does not start another engine.
    bool restart_ = false;
};
