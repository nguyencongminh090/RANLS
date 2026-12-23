#include "engine_controller.h"
#include "gomocup_protocol.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

EngineController::EngineController(GameState &gameState, EngineProcess &engine)
    : gameState_(gameState)
    , engine_(engine)
    , session_(makeEngineSession(engine, gameState.boardSize()))
    , protocol_(&session_->protocol())
{
    connectProtocolSignals();
    sent_ = engine_.signal_line_sent.connect([this](const auto &line) {
        signal_line_sent.emit(line);
    });
    session_->signal_search_started.connect([this](bool play) {
        searchIntent_ = play ? SearchIntent::Move : SearchIntent::Analysis;
        gameState_.setAnalyzing(true);
        setState(EngineState::Analyzing);
    });
    session_->signal_search_aborted.connect([this] { endSearch(); });
    session_->signal_health_changed.connect([this] { signal_health_changed.emit(); });
    session_->signal_crashed.connect([this] {
        if (state_ == EngineState::NotStarted || state_ == EngineState::Crashed) return;
        gameState_.setAnalyzing(false);
        searchIntent_ = SearchIntent::None;
        gameState_.flush();
        gameState_.clearAnalysisOverlay();
        setState(EngineState::Crashed);
    });
}

EngineController::~EngineController()
{
    boardChange_.disconnect();
    sent_.disconnect();
    // EngineSession owns all live callbacks and cancels I/O without pumping
    // the main context. Teardown is safe even after the main loop has quit.
    session_.reset();
}

void EngineController::connectProtocolSignals() {
    protocol_->signal_log.connect([this](EngineMessageType type, std::string line) {
        std::string typeStr;
        switch (type) {
            case EngineMessageType::Message: typeStr = "Message"; break;
            case EngineMessageType::Coord:   typeStr = "Coord"; break;
            case EngineMessageType::Error:   typeStr = "Error"; break;
            case EngineMessageType::Debug:   typeStr = "Debug"; break;
            default:                         typeStr = "Output"; break;
        }
        signal_engine_output.emit(typeStr, line);
    });

    protocol_->signal_move.connect([this](Coord move) {
        const bool wasSearching = (state_ == EngineState::Analyzing);
        // ANLZ-06: capture and consume the intent before deciding anything.
        // Both analyze() (YXNBEST) and requestEngineMove() end in the engine
        // emitting a bare coordinate line the same way, so state_ alone
        // cannot tell "search-completion marker, discard" apart from "a real
        // move the caller asked for, play it". Reset to None immediately so
        // a second/trailing coordinate line for the same finished search
        // (or one arriving after a stop already reset it) can't be
        // misread as a fresh request.
        const SearchIntent intent = searchIntent_;
        searchIntent_ = SearchIntent::None;

        if (wasSearching) {
            // UI-13 ordering: the search is over, but the board is still on the
            // just-searched position and no state-change handler has run yet.
            //  1. clear analyzing_ so GameState::makeMove() (driven by
            //     signal_engine_move below, for a Move-intent search) is
            //     accepted;
            //  2. flush the coalesced analysis for the searched position NOW —
            //     RT-01: immediate, not waiting for a tick, exactly one flush
            //     on completion — so its final PV/eval lands on that position's
            //     node before the board advances;
            //  3. THEN play the move, if intent says to (board advances, tree
            //     node for the reply ply is created);
            //  4. THEN transition to Idle — so state-change handlers
            //     (auto-move, control sensitivity) observe the played move and
            //     the already-delivered final analysis, and cannot preempt the
            //     flush for the searched position. Idle also re-enters
            //     scheduleAnalyzeModeRestart() via signal_state_changed, so a
            //     discarded Analysis-intent coordinate simply re-ponders the
            //     same position instead of being lost.
            gameState_.setAnalyzing(false);
            gameState_.flush();
            // PROTO-06: search over → the live overlay must vanish (Q4). The
            // BoardViewModel live-only gate already stops rendering it once
            // isAnalyzing() is false; this drops the data + repaints so no
            // stale mark can survive a converged one-shot analyze.
            gameState_.clearAnalysisOverlay();
        }

        // ANLZ-07: an analysis-intent search just completed — capture its
        // result (best move + eval text, already parsed into GameState by
        // signal_analysis) and compare it to the previous completed
        // analysis-intent result for this exact position. Identical means
        // the search has converged and re-running it would just repeat the
        // same request/response forever (the busy-loop this task fixes);
        // MainWindow::scheduleAnalyzeModeRestart() reads analysisConverged()
        // before re-arming. This must happen before the intent is discarded
        // below and regardless of whether the coordinate itself is played.
        if (wasSearching && intent == SearchIntent::Analysis) {
            auto path = gameState_.currentPath();
            AnalysisResult result = captureAnalysisResult();
            lastAnalysisConverged_ = haveLastAnalysis_
                && lastAnalysisPath_ == path
                && lastAnalysisResult_ == result;
            lastAnalysisPath_ = std::move(path);
            lastAnalysisResult_ = result;
            haveLastAnalysis_ = true;
        }

        // ANLZ-06: only a genuinely requested move (requestEngineMove(), the
        // ENG-02/UI-06 "engine plays <side>" path) is ever played. An
        // Analysis-intent coordinate — analyze()'s YXNBEST search reaching
        // its best move — is a search-completion marker only, never a move
        // the user or the auto-move logic asked for; playing it is exactly
        // the ANLZ-06 bug. Intent None (e.g. a late line after stopAnalysis()
        // already reset it) is likewise discarded.
        if (intent == SearchIntent::Move)
            signal_engine_move.emit(move);

        if (wasSearching)
            setState(EngineState::Idle);
    });

    protocol_->signal_analysis.connect([this](const std::vector<PVLine>& pvs, const EngineStatus& status) {
        // UI-04: only accept analysis while a search is actually in flight.
        // After STOP (or natural completion) the engine can still emit a few
        // trailing MESSAGE/INFO lines for the just-finished position; if the
        // user has meanwhile changed position, forwarding those would push the
        // previous position's PV rows onto the new one.
        if (!gameState_.isAnalyzing()) return;
        gameState_.setAnalysisData(pvs, status);
    });

    // PROTO-06: the live per-cell overlay channel — parallel to signal_analysis
    // above, never through setAnalysisData (no tree-node / eval-history writes).
    // Same UI-04 in-flight gate: ignore trailing overlay lines for a finished
    // search once the user has moved on.
    protocol_->signal_analysis_overlay.connect([this](const AnalysisOverlay &overlay) {
        if (!gameState_.isAnalyzing()) return;
        gameState_.setAnalysisOverlay(overlay);
    });

    // UI-04: a position change (move / undo / redo / New Game / load) discards
    // any analysis the protocol is still holding for the old position. The
    // model side (GameState::resetAnalysisState, STATE-01) already clears
    // pvLines_; this clears the upstream protocol buffer that feeds it so a
    // late async engine line can't refill it.
    boardChange_ = gameState_.signal_board_changed.connect([this]() {
        session_->positionChanged();
    });

    // PROTO-03: forward matched-on_reply sink actions. GomocupProtocol always
    // implements ICustomCommandSource, but signal_custom_action only ever
    // fires once a `.ptc` table is loaded AND a pattern matches — a
    // `.ptc`-less run is unaffected.
    if (auto *cs = dynamic_cast<ICustomCommandSource *>(protocol_)) {
        cs->signal_custom_action.connect(
            [this](const protoext::SinkAction &a) { signal_custom_action.emit(a); });
    }

    protocol_->signal_database_entry.connect([this](const DatabaseEntry& entry) {
        signal_database_entry.emit(entry);
    });
    protocol_->signal_database_refresh.connect([this]() {
        signal_database_refresh.emit();
    });
    protocol_->signal_database_done.connect([this]() {
        signal_database_done.emit();
    });
}

void EngineController::setState(EngineState next)
{
    if (state_ == next) return;
    state_ = next;
    signal_state_changed.emit(state_);
}

bool EngineController::isRunning() const
{
    // A stopping engine still reads input, but takes nothing new.
    return isUsable() && engine_.accepting();
}

bool EngineController::isUsable() const
{
    return state_ == EngineState::Starting || state_ == EngineState::Idle
        || state_ == EngineState::Analyzing;
}

// ─── Engine lifecycle ────────────────────────────────────────────────────────
void EngineController::startEngine()
{
    // Already starting/running: no-op. Crashed is a legitimate restart point.
    if (state_ != EngineState::NotStarted && state_ != EngineState::Crashed) return;

    const auto &cfg = gameState_.engineConfig();
    if (cfg.enginePath.empty()) return;

    setState(EngineState::Starting);
    // A state observer can synchronously cancel this startup.
    if (state_ != EngineState::Starting) return;

    // Register both extension formats before Idle observers refresh help.
    loadExtensionTable();
    if (state_ != EngineState::Starting) return;
    bool ok = session_->open(cfg);
    if (state_ != EngineState::Starting) return; // cancelled from a startup diagnostic
    if (!ok) {
        // ENG-01: honor EngineProcess::start()'s return value. Do not claim
        // a running state, and surface a visible error naming the path that
        // failed (routed to the bottom-panel console via signal_engine_output,
        // the same path used for all other engine-originated messages).
        signal_engine_output.emit("Error", "Failed to start engine: " + cfg.enginePath);
        setState(EngineState::NotStarted);
        return;
    }

    setState(EngineState::Idle);
}

void EngineController::loadExtensionTable()
{
    // Start clean: a reload must not inherit the previous session's table.
    extensionTable_.reset();
    auto *gp = dynamic_cast<GomocupProtocol *>(protocol_);
    if (gp) gp->setExtension(nullptr);

    const std::string &path = gameState_.engineConfig().protocolExtensionPath;
    if (path.empty() || !gp) return;

    std::ifstream in(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
    if (!in.is_open()) {
        signal_engine_output.emit("Error", "PTC: cannot open extension file: " + path);
        return;
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

    std::string err;
    auto reserved = protoext::builtinCommandNames();
    reserved.emplace_back("yxanalz");
    auto table = protoext::ExtensionTable::loadFromString(text, reserved, err);
    if (!table) {
        // Fail closed (Q3/Q5): engine still runs with only built-in behaviour.
        signal_engine_output.emit("Error", "PTC rejected (" + path + "): " + err);
        return;
    }

    extensionTable_ = std::make_shared<protoext::ExtensionTable>(std::move(*table));
    gp->setExtension(extensionTable_);
    signal_engine_output.emit(
        "Output", "PTC loaded: " + std::to_string(extensionTable_->commands().size()) +
                      " extension command(s) from " + path);
}

void EngineController::sendCustomCommand(const std::string &name,
                                        const std::vector<std::string> &args)
{
    if (isUsable()) session_->custom(name, args, gameState_.currentPath());
}

std::vector<std::string> EngineController::customCommandNames() const
{
    return session_->commandNames();
}

std::string EngineController::customCommandGroup(const std::string &name) const
{
    return session_->commandHelp(name);
}

void EngineController::stopEngine(std::function<void()> onComplete)
{
    restart_ = false;
    beginStop(std::move(onComplete), false);
}

bool EngineController::forceStop(uint64_t id)
{
    const auto health = session_->health();
    if (!isUsable() || !health.overdue() || health.id != id) return false;
    restart_ = false;
    beginStop(nullptr, true);
    return true;
}

void EngineController::beginStop(std::function<void()> onComplete, bool force)
{
    if (state_ == EngineState::NotStarted) {
        if (onComplete) onComplete();
        return;
    }

    if (state_ == EngineState::Stopping) {
        // Already stopping — chain this caller's completion onto the
        // in-flight shutdown instead of firing it early. Firing early would
        // let a caller (e.g. MainWindow::onQuit()) close/destroy `this`
        // before the original async stop has actually settled.
        if (onComplete) {
            auto prev = std::move(pendingStopComplete_);
            pendingStopComplete_ = [prev, onComplete]() {
                if (prev) prev();
                onComplete();
            };
        }
        return;
    }

    gameState_.setAnalyzing(false);
    searchIntent_ = SearchIntent::None;
    gameState_.flush();
    gameState_.clearAnalysisOverlay();
    setState(EngineState::Stopping);

    // Non-blocking: no g_usleep, no g_main_context_iteration (ENG-01). The UI
    // stays responsive and shows "Stopping" until this completes, either when
    // the process exits or when EngineProcess's grace-period timeout forces it.
    //
    // This completion callback may run long after this call returns (see
    // EngineProcess::stopAsync()) — possibly after `this` has been destroyed.
    // Guard with a weak_ptr to lifetimeGuard_ rather than touching `this`
    // unconditionally.
    std::weak_ptr<void> guard = lifetimeGuard_;
    auto completion = [this, guard, onComplete]() {
        if (guard.expired()) return; // EngineController was destroyed meanwhile.
        setState(EngineState::NotStarted);
        auto pending = std::move(pendingStopComplete_);
        if (onComplete) onComplete();
        if (pending) pending();
    };
    if (force) session_->kill(std::move(completion));
    else session_->shutdown(std::move(completion));
}

void EngineController::reloadEngine()
{
    restart_ = true;
    beginStop([this]() {
        if (!std::exchange(restart_, false)) return;
        startEngine();
        if (state_ == EngineState::Idle) sendConfig();
    }, false);
}

void EngineController::sendConfig()
{
    session_->configure(gameState_.boardSize(), gameState_.rule(), gameState_.engineConfig());
}

void EngineController::analyze()
{
    if (state_ == EngineState::Idle)
        session_->search(gameState_.currentPath(), std::max(1, gameState_.engineConfig().multiPV), {});
}

void EngineController::analyzeMoves(const std::vector<Coord> &moves)
{
    if (moves.empty()) return;
    if (state_ == EngineState::Analyzing) stopAnalysis();
    if (state_ == EngineState::Idle)
        session_->search(gameState_.currentPath(), static_cast<int>(moves.size()), moves);
}

void EngineController::requestEngineMove()
{
    if (state_ == EngineState::Idle) session_->search(gameState_.currentPath(), 0, {});
}

void EngineController::endSearch()
{
    searchIntent_ = SearchIntent::None;
    if (state_ != EngineState::Analyzing) return;
    gameState_.setAnalyzing(false);
    gameState_.flush();
    gameState_.clearAnalysisOverlay();
    setState(EngineState::Idle);
}

void EngineController::stopAnalysis()
{
    if (!isUsable()) return;
    session_->stopSearch();
    endSearch();
}

void EngineController::queryDatabase()
{
    database(DatabaseOperation::Query);
}

void EngineController::database(DatabaseOperation op, Coord target, std::string text)
{
    if (isUsable())
        session_->database(op, gameState_.currentPath(), target, std::move(text));
    else if (state_ == EngineState::Stopping && op != DatabaseOperation::Query)
        signal_engine_output.emit("Error", "Database changes were not sent: the engine is stopping");
}

void EngineController::sendRawCommand(const std::string &command)
{
    if (isUsable()) session_->raw(command);
}

// ANLZ-07: same "best move + eval" derivation EngineStatusView::update() uses
// for display (src/ui/engine_status.cpp) — prefer pvLines()[0] when present
// (it's the authoritative current-round best line), fall back to the raw
// EngineStatus otherwise. No new engine query: both are already parsed into
// GameState by the protocol's signal_analysis handler above.
EngineController::AnalysisResult EngineController::captureAnalysisResult() const
{
    const auto &pvs = gameState_.pvLines();
    const auto &status = gameState_.engineStatus();
    const PVLine *bestPv = !pvs.empty() && !pvs[0].moves.empty() ? &pvs[0] : nullptr;

    AnalysisResult result;
    result.bestMove = bestPv ? bestPv->moves.front() : status.bestMove;
    result.evalText = bestPv ? bestPv->evalText : status.evalText;
    return result;
}
