#pragma once

#include "board_state.h"   // GameRule, DEFAULT_BOARD_SIZE, MAX_BOARD_SIZE

#include <string>
#include <vector>
#include <cstdint>
#include <unordered_map>

/// UI Theme preset.
enum class AppTheme {
    System = 0,
    Light  = 1,
    Dark   = 2
};

enum class WinGraphMode {
    SingleSide = 0,   ///< One win-rate line, ALWAYS from Black's perspective, for
                      ///< every position, regardless of MatchConfig::enginePlays
                      ///< (UI-09 — reversed the UX-06 "follows the engine's side").
    BothSide   = 1    ///< Two perspective-correct lines: Black and White, each shown
                      ///< in that colour's own perspective.
};

/// Configuration for View/UI options.
struct ViewConfig {
    AppTheme theme           = AppTheme::Dark;
    /// I18N-03: UI language setting -- "system" (follow the desktop locale),
    /// or a supported code ("en", "vi"). Persisted as `language=`; any other
    /// stored value loads as "system".
    std::string language     = "system";
    bool     showMoveNumbers = true;
    bool     showCoordinates = true;
    bool     showDatabase    = true;
    WinGraphMode winGraphMode = WinGraphMode::BothSide;

    /// PROTO-06: master on/off for the live per-cell search overlay (winrate
    /// tags + lost/best/examined marks) drawn on the board while analyzing.
    /// Mirrors the original Yixin-Board `showanalysis`.
    bool     showSearchOverlay = true;
    /// PROTO-06: when false, hide only the winrate/mate *text tags* — the
    /// lost/best/examined marks stay. Mirrors Yixin-Board `showanalysiswinrate`.
    bool     showSearchWinrate = true;

    /// ANLZ-01: continuous background analysis. When true, MainWindow restarts
    /// the engine's analysis on the new current position after every position
    /// change (move / undo / redo / jump) so the WinGraph gains a real point
    /// for every visited ply. Persisted like the other UI toggles; on launch
    /// the engine only actually ponders once it is running.
    bool     analyzeMode     = false;

    // Hotkeys.
    std::string hotkeyAnalyze  = "F5";
    std::string hotkeyStop     = "Escape";
    std::string hotkeyUndo     = "Ctrl+Z";
    std::string hotkeyRedo     = "Ctrl+Y";
    std::string hotkeyNewGame  = "Ctrl+N";

    /// PAL-02: ids of the most recently run command-palette items, newest
    /// first (capped at 50 by palette_recent::touch). Persisted comma-joined.
    std::vector<std::string> paletteRecent;
};

/// Which side, if any, the engine plays automatically (UI-06). `Off` (the
/// default) means the engine never self-moves — the toolbar Analyze/Stop
/// one-shot path is the only way to invoke it.
enum class EnginePlaysSide {
    Off   = 0,
    Black = 1,
    White = 2
};

/// ENG-02: pure predicate — is it the engine's turn to move, given the side it
/// is assigned to play and the current side-to-move? `Off` is never the
/// engine's turn. Single source of truth for the "engine's turn" check, shared
/// by MainWindow's auto-move path and the revert-on-manual-intervention path.
inline bool isEnginesTurn(EnginePlaysSide plays, Stone sideToMove) {
    return (plays == EnginePlaysSide::Black && sideToMove == Stone::Black)
        || (plays == EnginePlaysSide::White && sideToMove == Stone::White);
}

/// Match / play configuration (UI-06). Kept separate from EngineConfig and
/// ViewConfig on purpose — this governs auto-play behaviour, not engine
/// search parameters or UI presentation.
struct MatchConfig {
    EnginePlaysSide enginePlays = EnginePlaysSide::Off;
};

/// Persistence shape for the last-selected game rule and board size (STATE-04).
/// This is the *settings-file* representation only — GameState keeps its own
/// `rule_` / board members and its `setRule()` / `newGame()` API. `rule` is a
/// global preference restored on every launch; `boardSize` is the default size
/// for future launches and New Game.
struct GameSetupConfig {
    GameRule rule      = GameRule::Freestyle;
    int      boardSize = DEFAULT_BOARD_SIZE;
};

/// Engine configuration.
struct EngineConfig {
    std::string enginePath = "engine/pbrain-rapfi";
    std::string engineArguments;         ///< GLib argument quoting without a shell
    std::string engineWorkingDirectory;  ///< Empty inherits the application directory
    std::string protocolProfilePath;     ///< Empty = Rapfi defaults, "gomocup" = plain peer
    int         stopTimeoutMs = 750;
    // Shutdown budgets (ENG-06). Not stored in the settings file.
    int         exitTimeoutMs = 2000;      ///< to exit after END
    int         databaseTimeoutMs = 10000; ///< each step while a database is in use
    int         shutdownTimeoutMs = 15000; ///< the whole shutdown
    bool        useYxStop = false;
    int64_t     timeoutTurn   = 0;          ///< ms per turn (0 = unlimited)
    int64_t     timeoutMatch  = 0;          ///< ms per match (0 = unlimited)
    int         increment     = 0;          ///< time increment ms
    int         maxDepth      = 100;
    int64_t     maxNodes      = 0;          ///< 0 = unlimited
    int         threads       = 1;
    int         hashSizeMB    = 256;
    int         multiPV       = 1;          ///< Set via commands (e.g. !analyze N)
    int         showDetail    = 3;          ///< PROTO-05: INFO SHOW_DETAIL value (0..3).
                                            ///< 3 = REALTIME feed + per-depth INFO PV blocks.
                                            ///< Emitted before customParams, so a user
                                            ///< SHOW_DETAIL in customParams still wins.
    std::string protocolExtensionPath;      ///< PROTO-03: optional .ptc file (empty = none)
    std::unordered_map<std::string, std::string> customParams; ///< For unknown INFO keys
};
