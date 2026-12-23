#include "gomocup_protocol.h"
#include "gomocup_record.h"

#include <gomo/core/token.hpp>
#include <gomo/parse/gomocup_parser.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace {
namespace lex = gomo::lex;

// Shared with the 1..99 limit in !analyze. Check the rank before touching
// any status, per-PV state or vector indexed by the engine.
constexpr int kMaxPVCount = 99;

double cpToWinrate(double cp, double scale) {
    return 1.0 / (1.0 + std::exp(-cp / scale));
}

std::string coordToEngine(Coord c) {
    return lex::formatCoord({c.y, c.x});
}

// libgomo preserves the order of numeric fields. Yixin sends row,column.
Coord fromWire(gomo::Coord point) {
    return {point.y, point.x};
}

// The point label A1 is at the bottom left in Rapfi's flipY_X mode.
std::optional<Coord> labelPoint(std::string_view text, int boardSize) {
    if (text.size() < 2 || text[1] < '0' || text[1] > '9') return std::nullopt;
    std::string upper;
    if (text.front() >= 'a' && text.front() <= 'z') {
        upper = text;
        upper.front() -= 'a' - 'A';
        text = upper;
    }
    if (auto c = lex::parseLabel(text)) return Coord{c->x, boardSize - 1 - c->y};
    return std::nullopt;
}

Coord yixinPoint(std::string_view text, int boardSize) {
    if (auto c = lex::parseCoord(text)) return fromWire(*c);
    return labelPoint(text, boardSize).value_or(Coord{});
}

std::vector<Coord> yixinPath(std::span<const lex::Lexeme> words, int boardSize) {
    std::vector<Coord> moves;
    moves.reserve(words.size());
    for (auto word : words) {
        Coord c = yixinPoint(word.text, boardSize);
        if (!c.isValid(boardSize)) break;
        moves.push_back(c);
    }
    return moves;
}

// libgomo accepts +M for mate, but numeric evaluations use no leading plus.
std::string_view scoreToken(std::string_view text) {
    if (text == "D") return "0";
    if (text.size() > 1 && text.front() == '+' && text[1] >= '0' && text[1] <= '9')
        text.remove_prefix(1);
    return text;
}

std::string countToken(std::string_view text) {
    // Older engines also use lower-case suffixes and B for a billion.
    std::string count{text};
    switch (count.back()) {
    case 'k': count.back() = 'K'; break;
    case 'm': count.back() = 'M'; break;
    case 'b': case 'B': case 'g': count.back() = 'G'; break;
    }
    return count;
}

// Rapfi reports nodes/ms and sometimes seconds, both with fractional units.
std::optional<int64_t> scaleByThousand(std::string_view text) {
    const auto n = lex::parseDouble(text);
    if (!n || !std::isfinite(*n) || *n < 0 ||
        *n * 1000 >= static_cast<double>(std::numeric_limits<int64_t>::max()))
        return std::nullopt;
    return std::llround(*n * 1000);
}

// INFO and MESSAGE share the same side-to-move evaluation. Unknown mate
// distances keep their engine text without inventing a number of moves.
void applyScore(PVLine &pv, gomo::Score score, double scale) {
    using Kind = gomo::Score::Kind;
    pv.evalText = lex::formatScore(score);
    pv.mateStep = 0;
    switch (score.kind) {
    case Kind::Eval:
        pv.score = cpToWinrate(score.value, scale);
        break;
    case Kind::MateIn:
    case Kind::MateUnknown:
        pv.mateStep = score.value;
        pv.score = 1.0;
        break;
    case Kind::MatedIn:
    case Kind::MatedUnknown:
        pv.mateStep = -score.value;
        pv.score = 0.0;
        break;
    }
}

void updateEvaluation(EngineStatus &status, const PVLine &pv) {
    status.winrate = pv.score;
    status.mateStep = pv.mateStep;
    status.evalText = pv.evalText;
}

PVLine initialPV(const EngineStatus &status) {
    PVLine pv;
    pv.depth = status.depth;
    pv.selDepth = status.selDepth;
    pv.score = status.winrate;
    pv.mateStep = status.mateStep;
    pv.evalText = status.evalText;
    return pv;
}

// libgomo's InfoEvent has no selective depth or speed. Keep those two
// fields alongside the event and normalize the dialect before parsing.
// In particular, once a label and a numeric point become gomo::Coord,
// their different Yixin coordinate conventions can no longer be recovered.
struct RapfiMessage {
    std::string line{"MESSAGE "};
    std::optional<int> selDepth;
    std::optional<int64_t> nps;
    bool draw = false;
};

RapfiMessage adaptMessage(std::string_view msg, int boardSize) {
    RapfiMessage out;
    const auto words = lex::splitLexemes(msg, "|");
    if (words.empty()) return out;
    const auto head = words.front().text;
    const bool normal = head.starts_with('(') || head == "Depth" || head == "Speed";
    const bool compact = head == "depth" || head == "multipv" || head == "d" ||
                         head == "ev" || head == "eval" || head == "n" || head == "nps" ||
                         head == "n/ms" || head == "seldepth" || head == "tm" ||
                         head == "time" || head == "w" || head == "pv";
    if (!normal && !compact && head != "Bestline") {
        out.line += msg;
        return out;
    }

    // libgomo attaches visits and rates to ranked candidates. A single-PV
    // engine can omit the rank even when it prints both fields.
    const bool ranked = head == "multipv" ||
        (head == "depth" && std::ranges::find(words, "multipv", &lex::Lexeme::text) != words.end());
    if (compact && !ranked) out.line += "multipv 1 ";
    bool inPV = head == "Bestline";
    bool sawWinrate = false;
    size_t start = 0;
    for (size_t i = 0; i < words.size(); ++i) {
        const auto [text, column] = words[i];
        const auto prev = i ? words[i - 1].text : std::string_view{};
        const auto next = i + 1 < words.size() ? words[i + 1].text : std::string_view{};
        auto replace = [&](std::string_view value) {
            out.line.append(msg.substr(start, column - start)).append(value);
            start = column + text.size();
        };

        if (inPV || normal) {
            if (auto point = labelPoint(text, boardSize)) {
                replace(coordToEngine(*point));
                continue;
            }
        }
        if (inPV) continue;

        if (compact && i % 2 == 0) {
            if (text == "pv") inPV = true;
            else if (text == "eval") replace("ev");
            else if (text == "time") replace("tm");
            else if (text == "w") sawWinrate = true;
            // After a win rate, d is the MCTS draw rate.
            else if (text == "d" && !sawWinrate && lex::parseRange(next)) replace("depth");
            continue;
        }
        if (prev == "Eval" || prev == "ev" || prev == "eval" ||
            (i == 1 && head.starts_with('('))) {
            out.draw = text == "D";
            if (auto score = scoreToken(text); score != text) replace(score);
        } else if (prev == "Depth" || prev == "depth" || (prev == "d" && !sawWinrate) ||
                   (i == 2 && head.starts_with('('))) {
            if (auto range = lex::parseRange(text)) out.selDepth = range->high;
        } else if (prev == "SD" || prev == "seldepth") {
            out.selDepth = lex::parseNatural(text);
        } else if (prev == "n/ms") {
            out.nps = scaleByThousand(text);
        } else if (prev == "Speed" || prev == "nps" || prev == "n" || prev == "v" ||
                   prev == "Node" || prev == "Visit" || prev == "V") {
            const auto count = countToken(text);
            if (count != text) replace(count);
            if (prev == "Speed" || prev == "nps") out.nps = lex::parseCount(count);
        } else if (prev == "Time" && !lex::parseDuration(text)) {
            if (text.ends_with('s')) {
                if (auto ms = scaleByThousand(text.substr(0, text.size() - 1)))
                    replace(std::to_string(*ms) + "ms");
            } else if (lex::parseNatural(text)) {
                replace(std::string{text} + "ms");
            }
        }
    }
    out.line += msg.substr(start);
    return out;
}

std::string overlayTagText(const PVLine &pv) {
    if (pv.mateStep || pv.evalText == "+M*" || pv.evalText == "-M*") return pv.evalText;
    if (pv.evalText == "D" || pv.evalText == "0") return "D";
    int pct = static_cast<int>(std::lround(std::clamp(pv.score, 0.0, 1.0) * 100.0));
    return std::to_string(std::clamp(pct, 1, 99)) + "%";
}
} // namespace

GomocupProtocol::GomocupProtocol(int boardSize) : boardSize_(boardSize) {}

std::vector<std::string> GomocupProtocol::generateStart(int boardSize) {
    boardSize_ = boardSize;
    // PROTO-05: YXSHOWINFO unconditionally, before START (protocol.md §1.1 /
    // §9.2). It is a one-way, idempotent flag flip that (a) upgrades Rapfi's
    // messageMode BRIEF->NORMAL so the per-depth `Depth ...` and per-candidate
    // `(n) ...` MESSAGE lines the parser already understands actually get
    // emitted, and (b) silences "unknown command" errors for the rest of the
    // session -- the accepted tradeoff being that console typos also stop
    // being reported (see docs/fix-log/2026-09-07-proto-05-*).
    return {"YXSHOWINFO", "START " + std::to_string(boardSize)};
}

std::vector<std::string> GomocupProtocol::generateRule(GameRule rule) {
    return {"INFO rule " + std::to_string(static_cast<int>(rule))};
}

std::vector<std::string> GomocupProtocol::generateConfig(const EngineConfig& cfg) {
    std::vector<std::string> cmds;
    cmds.push_back("INFO timeout_turn " + std::to_string(cfg.timeoutTurn));
    cmds.push_back("INFO timeout_match " + std::to_string(cfg.timeoutMatch));
    cmds.push_back("INFO time_increment " + std::to_string(cfg.increment));
    cmds.push_back("INFO max_depth " + std::to_string(cfg.maxDepth));
    cmds.push_back("INFO max_node " + std::to_string(cfg.maxNodes));
    cmds.push_back("INFO thread_num " + std::to_string(cfg.threads));
    cmds.push_back("INFO hash_size " + std::to_string(static_cast<int64_t>(cfg.hashSizeMB) * 1024));
    // PROTO-05: configurable SHOW_DETAIL (was hardcoded 0, which suppressed
    // every incremental analysis stream the parser is written to consume).
    // Default 3 = REALTIME + per-depth INFO PV blocks. Emitted BEFORE the
    // customParams loop so a user-supplied SHOW_DETAIL in customParams (the
    // command_dispatcher.cpp `!set show_detail N` path) still wins by being
    // the last write on the wire.
    int showDetail = cfg.showDetail < 0 ? 0 : (cfg.showDetail > 3 ? 3 : cfg.showDetail);
    cmds.push_back("INFO SHOW_DETAIL " + std::to_string(showDetail));

    for (const auto& [key, val] : cfg.customParams) {
        cmds.push_back("INFO " + key + " " + val);
    }
    
    return cmds;
}

void GomocupProtocol::clearAnalysisState() {
    // UI-04: drop everything accumulated for the previous think so a stale,
    // late-arriving engine message for an old position cannot repopulate
    // currentPVs_ and leave phantom PV rows on the new position. Called both
    // at the start of a fresh analysis (below) and on every position change
    // (EngineController wires this to GameState::signal_board_changed).
    currentPVs_.clear();
    currentStatus_   = {};
    currentPVIndex_  = 0;
    infoWinrates_.clear();
    roundId_     = 0;
    rankedRound_ = 0;
    infoNumPV_   = 0;
    pvRound_.clear();
    pvInfoRound_.clear();
    reportRound_[0].clear();
    reportRound_[1].clear();
    tagRound_.clear();
    // PROTO-06: the live per-cell overlay is per-think too — drop it here so a
    // stale REALTIME/tag cell can't survive a position change or a fresh
    // analyze. GameState clears its own copy + repaints (resetAnalysisState).
    overlay_.clear();
    resetCurrentPVState();
}

void GomocupProtocol::emitOverlay() {
    signal_analysis_overlay.emit(overlay_);
}

std::vector<std::string> GomocupProtocol::generateAnalyzeRequest(const std::vector<Coord>& path, int multiPV) {
    std::vector<std::string> cmds;

    clearAnalysisState();

    cmds.push_back("YXBOARD");
    for (size_t i = 0; i < path.size(); ++i) {
        int color = (i % 2 == 0) ? 1 : 2;
        cmds.push_back(coordToEngine(path[i]) + "," + std::to_string(color));
    }
    cmds.push_back("DONE");
    cmds.push_back("YXNBEST " + std::to_string(multiPV));
    return cmds;
}

std::vector<std::string> GomocupProtocol::generateAnalyzeMovesRequest(const std::vector<Coord>& path,
                                                                      const std::vector<Coord>& moves) {
    std::vector<std::string> cmds;

    // Same fresh-think reset as generateAnalyzeRequest(): a YXANALZ run is a
    // full search that repopulates currentPVs_/overlay_ from scratch (UI-04).
    clearAnalysisState();

    // Position block first — identical shape/colour alternation to
    // generateAnalyzeRequest(): YXBOARD sets the position for analysis only,
    // it never starts a search of its own.
    cmds.push_back("YXBOARD");
    for (size_t i = 0; i < path.size(); ++i) {
        int color = (i % 2 == 0) ? 1 : 2;
        cmds.push_back(coordToEngine(path[i]) + "," + std::to_string(color));
    }
    cmds.push_back("DONE");

    // PROTO-07: then the explicit root-move allow-list. Rapfi reads the
    // coordinate tokens one at a time (`std::cin >> token`), so one coordinate
    // per line is legal and keeps arbitrarily long lists off a single line.
    // Every coordinate goes through the same coordToEngine() conversion as the
    // path above — no axis special-casing here.
    cmds.push_back("YXANALZ");
    for (const auto& m : moves) {
        cmds.push_back(coordToEngine(m));
    }
    cmds.push_back("DONE");
    return cmds;
}

std::vector<std::string> GomocupProtocol::generateMoveRequest(const std::vector<Coord>& path) {
    std::vector<std::string> cmds;

    clearAnalysisState();

    // Unlike YXBOARD (analysis only), a bare BOARD ... DONE block replaces the
    // position AND starts a search for the side-to-move's reply, which the
    // engine returns as a single coordinate line (parsed into signal_move).
    // UI-06 relies on that reply to auto-play the engine's move. An empty block
    // asks for the first move, also while the engine still has old stones,
    // which BEGIN does not allow (PROTO-14).
    cmds.push_back("BOARD");
    for (size_t i = 0; i < path.size(); ++i) {
        int color = (i % 2 == 0) ? 1 : 2;
        cmds.push_back(coordToEngine(path[i]) + "," + std::to_string(color));
    }
    cmds.push_back("DONE");
    return cmds;
}

std::string GomocupProtocol::generateStop() {
    return "STOP";
}

std::string GomocupProtocol::generateQuit() {
    return "END";
}

std::vector<std::string> GomocupProtocol::generateDatabaseQuery(const std::vector<Coord>& path) {
    // PROTO-03 (reverted, see docs/fix-log/2026-09-05-proto-03-database-query-missing-color.md's
    // correction note): this bare "y,x" shape, no color field, is correct as
    // written — a captured transcript with 12 back-to-back yxquerydatabaseallt
    // calls in exactly this format, zero errors, confirmed it. Do not add a
    // color suffix here; the actual bug was PROTO-04 (a send/receive race in
    // EngineController), not this format.
    std::vector<std::string> cmds;
    cmds.push_back("yxquerydatabaseallt");
    for (const auto& c : path) {
        cmds.push_back(std::to_string(c.y) + "," + std::to_string(c.x));
    }
    cmds.push_back("DONE");
    return cmds;
}

GomocupRecord GomocupRecord::decode(std::string_view line, int boardSize)
{
    const auto wire = lex::restOfLine(line, line.find_first_not_of(" \t\r\n"));
    const auto command = wire.substr(0, wire.find_first_of(" \t"));
    GomocupRecord result;
    if (command == "INFO") {
        result.event = gomo::MessageEvent{std::string(wire)};
    } else if (command == "MESSAGE") {
        auto msg = lex::restOfLine(wire, wire.find_first_not_of(" \t", command.size()));
        if (msg.starts_with("REALTIME ") || msg.starts_with("DATABASE")) {
            result.event = gomo::MessageEvent{std::string(msg)};
        } else {
            constexpr std::string_view pondering = "[Pondering] ";
            if (msg.starts_with(pondering)) msg.remove_prefix(pondering.size());
            const auto report = adaptMessage(msg, boardSize);
            result.event = gomo::parse::parseGomocupLine(report.line);
            result.selDepth = report.selDepth;
            result.nps = report.nps;
            result.draw = report.draw;
        }
    } else {
        result.event = gomo::parse::parseGomocupLine(wire);
    }
    return result;
}

void GomocupProtocol::parseLine(const std::string &line)
{
    receive(line, GomocupRecord::decode(line, boardSize_), true, true);
}

void GomocupProtocol::receive(const std::string &line, const GomocupRecord &record,
                              bool deliverMove, bool deliverDatabase)
{
    const auto wire = lex::restOfLine(line, line.find_first_not_of(" \t\r\n"));
    const auto command = wire.substr(0, wire.find_first_of(" \t"));
    const auto &event = record.event;
    auto logRaw = [&](EngineMessageType type) {
        if (!record.replayed) signal_log.emit(type, line);
    };
    if (record.mapped) {
        if (const auto *custom = std::get_if<gomo::CustomEvent>(&event)) {
            if (custom->tag == "databaseDone" || custom->tag == "databaseRefresh") {
                logRaw(EngineMessageType::Message);
                if (deliverDatabase) {
                    if (custom->tag == "databaseDone") signal_database_done.emit();
                    else signal_database_refresh.emit();
                }
                return;
            }
            std::string text = custom->tag;
            for (const auto &[key, value] : custom->fields)
                text += " " + key + "=" + gomo::format(value);
            signal_log.emit(EngineMessageType::Output, text);
        } else if (std::holds_alternative<gomo::InfoEvent>(event)) {
            parseMessage({}, record);
        } else if (const auto *message = std::get_if<gomo::MessageEvent>(&event)) {
            signal_log.emit(EngineMessageType::Message, message->text);
        }
        if (command != "INFO") logRaw(EngineMessageType::Output);
        return;
    }
    if (command == "INFO") {
        parseInfo(wire.substr(command.size()));
        return;
    }
    if (command == "MESSAGE") {
        logRaw(EngineMessageType::Message);
        const auto msg = lex::restOfLine(wire, wire.find_first_not_of(" \t", command.size()));
        if (!msg.empty() && (deliverDatabase || !msg.starts_with("DATABASE")))
            parseMessage(msg, record);
        return;
    }
    if (const auto *best = std::get_if<gomo::BestMoveEvent>(&event)) {
        logRaw(EngineMessageType::Coord);
        const Coord move = fromWire(best->coord);
        if (deliverMove && move.isValid(boardSize_)) signal_move.emit(move);
        return;
    }
    const bool error = std::holds_alternative<gomo::ErrorEvent>(event) || command == "UNKNOWN";
    logRaw(error ? EngineMessageType::Error : EngineMessageType::Output);
    if (!wire.empty() && wire != "OK") tryExtensionReply(line);
}

// ── PROTO-03: extension table ───────────────────────────────────────────────
void GomocupProtocol::setExtension(std::shared_ptr<protoext::ExtensionTable> table)
{
    ext_ = std::move(table);
}

void GomocupProtocol::tryExtensionReply(const std::string &line)
{
    if (!ext_) return;
    ext_->matchReply(
        line,
        [this](const protoext::SinkAction &action) { signal_custom_action.emit(action); },
        [this](const std::string &msg) { signal_log.emit(EngineMessageType::Debug, msg); });
}

std::vector<std::string> GomocupProtocol::customCommandNames() const
{
    return ext_ ? ext_->commandNames() : std::vector<std::string>{};
}

std::string GomocupProtocol::customCommandGroup(const std::string &name) const
{
    if (!ext_) return {};
    const auto *cmd = ext_->find(name);
    return cmd ? cmd->group : std::string{};
}

std::vector<std::string> GomocupProtocol::generateCustom(
    const std::string              &name,
    const std::vector<std::string> &args,
    const std::vector<Coord>       &path)
{
    if (!ext_) return {};

    // Precompute per-item x/y/color — color alternates by index, identical to
    // generateAnalyzeRequest()'s `(i % 2 == 0) ? 1 : 2`.
    std::vector<protoext::PathItem> items;
    items.reserve(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        protoext::PathItem it;
        it.x = path[i].x;
        it.y = path[i].y;
        it.color = (i % 2 == 0) ? 1 : 2;
        items.push_back(it);
    }

    std::vector<std::string> out;
    std::string err;
    if (!ext_->generateSend(name, args, items, out, err)) {
        signal_log.emit(EngineMessageType::Error, "PTC command '" + name + "': " + err);
        return {};
    }
    return out;
}

void GomocupProtocol::resetCurrentPVState() {
    currentPv_ = initialPV(currentStatus_);
    currentPvHasInfoWinrate_ = false;
}

void GomocupProtocol::parseMessage(std::string_view msg, const GomocupRecord &report) {
    if (msg.starts_with("REALTIME ")) {
        parseRealtime(msg.substr(9));
        return;
    }
    if (msg == "DATABASE" || msg.starts_with("DATABASE ")) {
        parseDatabase(msg.substr(8));
        return;
    }

    constexpr std::string_view pondering = "[Pondering] ";
    if (msg.starts_with(pondering)) msg.remove_prefix(pondering.size());
    const auto *info = std::get_if<gomo::InfoEvent>(&report.event);
    if (!info) {
        // A speed-only summary has no field representable in InfoEvent.
        if (report.nps && (msg.starts_with("Speed ") || msg.starts_with("nps ") ||
                           msg.starts_with("n/ms "))) {
            currentStatus_.nps = *report.nps;
            signal_analysis.emit(currentPVs_, currentStatus_);
        }
        return;
    }

    // One Gomocup line describes at most one candidate. Only rank one is
    // promoted to the event's top-level score and principal variation.
    const auto *candidate = info->candidates.empty() ? nullptr : &info->candidates.front();
    const int rank = candidate ? candidate->rank.value_or(1) : 1;
    if (rank < 1 || rank > kMaxPVCount) {
        signal_log.emit(EngineMessageType::Error,
                        "GomocupProtocol: rejected out-of-range PV rank " + std::to_string(rank));
        return;
    }
    const int idx = rank - 1;
    PVLine pv = initialPV(currentStatus_);
    if (info->depth) pv.depth = *info->depth;
    if (report.selDepth) pv.selDepth = *report.selDepth;
    if (candidate && candidate->visits) pv.nodes = *candidate->visits;

    currentStatus_.depth = std::max(currentStatus_.depth, pv.depth);
    currentStatus_.selDepth = std::max(currentStatus_.selDepth, pv.selDepth);
    if (info->nodes) currentStatus_.nodes = *info->nodes;
    if (info->elapsed) currentStatus_.timeMs = info->elapsed->count();
    if (report.nps) currentStatus_.nps = *report.nps;

    const auto &score = candidate ? candidate->score : info->score;
    if (score) applyScore(pv, *score, cpScale_);
    if (report.draw) pv.evalText = "D";
    if (!score || score->kind == gomo::Score::Kind::Eval) {
        if (candidate && candidate->winrate) pv.score = *candidate->winrate;
        // INFO carries more precision than a rounded MESSAGE percentage.
        if (score && idx < static_cast<int>(infoWinrates_.size())) {
            const auto &known = infoWinrates_[idx];
            if (known.valid && known.evalText == pv.evalText) pv.score = known.winrate;
        }
    }
    if (idx == 0) updateEvaluation(currentStatus_, pv);

    const auto &path = candidate ? candidate->principalVariation : info->principalVariation;
    pv.moves.reserve(path.size());
    for (auto point : path) {
        const Coord c = fromWire(point);
        if (!c.isValid(boardSize_)) break;
        pv.moves.push_back(c);
    }
    if (pv.moves.empty()) {
        signal_analysis.emit(currentPVs_, currentStatus_);
        return;
    }

    // The closing Bestline only replaces the line. Keep the candidate's
    // visits even when the preceding Speed summary updated the search total.
    MsgKind kind = MsgKind::Ranked;
    if (msg.starts_with("Bestline ")) {
        kind = MsgKind::Bestline;
        if (!currentPVs_.empty()) pv.nodes = currentPVs_.front().nodes;
    } else if (msg.starts_with("Depth ")) {
        kind = MsgKind::DepthSummary;
    }
    commitMessagePV(idx, std::move(pv), kind);
}

void GomocupProtocol::parseRealtime(std::string_view data) {
    const auto words = lex::splitLexemes(data);
    if (words.empty()) return;
    const auto key = words[0].text;
    if (key == "REFRESH") {
        overlay_.clearPos();
        emitOverlay();
        return;
    }
    if (words.size() < 2) return;
    const auto value = words[1].text;
    if (key == "PV") {
        PVLine pv = initialPV(currentStatus_);
        pv.moves = yixinPath(std::span{words}.subspan(1), boardSize_);
        if (pv.moves.empty()) return;
        pv.pvIndex = 1;
        ensureRow(0);
        currentPVs_.front() = std::move(pv);
        signal_analysis.emit(currentPVs_, currentStatus_);
        return;
    }
    if (key == "VAL") {
        if (auto cp = lex::parseDouble(value); cp && std::isfinite(*cp)) {
            currentStatus_.winrate = cpToWinrate(*cp, cpScale_);
            currentStatus_.mateStep = 0;
            currentStatus_.evalText.clear();
        }
        return;
    }

    const Coord c = yixinPoint(value, boardSize_);
    if (!c.isValid(boardSize_)) return;
    if (key == "BEST") {
        currentStatus_.bestMove = c;
        overlay_.bestMove = c;
        signal_analysis.emit(currentPVs_, currentStatus_);
    } else if (key == "POS" || key == "DONE") {
        overlay_.cells[c].pos = key == "POS" ? 2 : 1;
    } else if (key == "LOST") {
        overlay_.cells[c].lost = true;
    } else {
        return;
    }
    emitOverlay();
}

void GomocupProtocol::parseInfo(std::string_view info) {
    const auto words = lex::splitLexemes(info);
    if (words.size() < 2) return;
    const auto key = words[0].text;
    const auto value = words[1].text;

    if (key == "PV") {
        if (value == "DONE") {
            onPVDone();
        } else if (auto idx = lex::parseNatural(value); idx && *idx < kMaxPVCount) {
            currentPVIndex_ = *idx;
            resetCurrentPVState();
        } else {
            signal_log.emit(EngineMessageType::Error,
                            "GomocupProtocol: rejected out-of-range/non-numeric PV index '"
                            + std::string{value} + "'");
        }
    } else if (key == "NUMPV") {
        const auto count = lex::parseNatural(value);
        if (!count || *count == 0) return;
        infoNumPV_ = std::min(*count, kMaxPVCount);
        if (*count > kMaxPVCount) {
            signal_log.emit(EngineMessageType::Error,
                            "GomocupProtocol: NUMPV " + std::to_string(*count) +
                            " exceeds max " + std::to_string(kMaxPVCount) + "; clamped");
        }
        // Only shrink here. Completed blocks grow the list row by row.
        if (static_cast<int>(currentPVs_.size()) > infoNumPV_) {
            currentPVs_.resize(infoNumPV_);
            pvRound_.resize(infoNumPV_);
            pvInfoRound_.resize(infoNumPV_);
        }
    } else if (key == "DEPTH") {
        if (auto depth = lex::parseNatural(value)) {
            currentPv_.depth = *depth;
            currentStatus_.depth = std::max(currentStatus_.depth, *depth);
        }
    } else if (key == "SELDEPTH") {
        if (auto depth = lex::parseNatural(value)) {
            currentPv_.selDepth = *depth;
            currentStatus_.selDepth = std::max(currentStatus_.selDepth, *depth);
        }
    } else if (key == "BESTLINE") {
        currentPv_.moves = yixinPath(std::span{words}.subspan(1), boardSize_);
    } else if (key == "EVAL") {
        if (auto score = lex::parseScore(scoreToken(value))) {
            const double winrate = currentPv_.score;
            applyScore(currentPv_, *score, cpScale_);
            if (value == "D") currentPv_.evalText = "D";
            if (currentPvHasInfoWinrate_ && score->kind == gomo::Score::Kind::Eval)
                currentPv_.score = winrate;
            if (currentPVIndex_ == 0) updateEvaluation(currentStatus_, currentPv_);
        }
    } else if (key == "WINRATE") {
        if (auto winrate = lex::parseUnitRate(value)) {
            currentPv_.score = *winrate;
            currentPvHasInfoWinrate_ = true;
            if (currentPVIndex_ == 0) currentStatus_.winrate = *winrate;
        }
    } else if (key == "NPS" || key == "SPEED") {
        if (auto speed = lex::parseCount(value)) currentStatus_.nps = *speed;
    } else if (key == "NODES") {
        if (auto visits = lex::parseCount(value)) currentPv_.nodes = *visits;
    } else if (key == "TOTALNODES") {
        if (auto nodes = lex::parseCount(value)) currentStatus_.nodes = *nodes;
    } else if (key == "TIME" || key == "TOTALTIME") {
        if (auto ms = lex::parseInt(value); ms && *ms >= 0) currentStatus_.timeMs = *ms;
    }
}

void GomocupProtocol::onPVDone() {
    const int idx = currentPVIndex_;
    beginReport(PvSource::Info, idx);
    ensureRow(idx);

    PVLine &pv = currentPVs_[idx];
    if (currentPv_.moves.empty()) currentPv_.moves = pv.moves;
    currentPv_.pvIndex = idx + 1;
    pv = currentPv_;
    pvRound_[idx] = roundId_;
    pvInfoRound_[idx] = roundId_;

    if (currentPvHasInfoWinrate_) {
        if (idx >= static_cast<int>(infoWinrates_.size())) infoWinrates_.resize(idx + 1);
        infoWinrates_[idx] = {true, pv.score, pv.evalText};
        if (pv.mateStep == 0) learnCpScale(pv.evalText, pv.score);
    }
    if (idx == 0 && !pv.moves.empty()) currentStatus_.bestMove = pv.moves.front();
    stampTag(pv);
    if (infoNumPV_ > 0 && idx + 1 >= infoNumPV_) pruneStale(roundId_);

    signal_analysis.emit(currentPVs_, currentStatus_);
    emitOverlay();
}

// PROTO-09: a MESSAGE eval that has no matching INFO record (the end-of-search
// summary of another thread, a line printed between two INFO blocks) used to be
// converted with a hardcoded /200 — on an engine whose scale is ≈116 that made
// the status winrate jump by several points for one line and back. Every INFO
// (EVAL cp, WINRATE w) pair gives the engine's real sigmoid scale exactly:
//   w = 1 / (1 + exp(-cp / k))  =>  k = cp / ln(w / (1 - w)).
void GomocupProtocol::learnCpScale(const std::string &evalText, double winrate) {
    const auto eval = lex::parseInt(evalText);
    if (!eval) return;
    const double cp = static_cast<double>(*eval);
    // Near cp 0 / w 0.5 (and at the saturated ends) the quotient is noise.
    if (std::fabs(cp) < 20.0 || winrate < 0.02 || winrate > 0.98) return;
    const double logit = std::log(winrate / (1.0 - winrate));
    if (std::fabs(logit) < 0.05) return;
    const double k = cp / logit;
    if (k >= 20.0 && k <= 2000.0) cpScale_ = k;
}

// ── PROTO-09: round bookkeeping ─────────────────────────────────────────────
void GomocupProtocol::beginReport(PvSource src, int idx) {
    auto &seen = reportRound_[static_cast<int>(src)];
    if (idx >= static_cast<int>(seen.size())) seen.resize(idx + 1, 0);
    if (roundId_ == 0 || seen[idx] == roundId_) {
        // The round that just ended is now known in full: drop what it did
        // not refresh (rows/tags left over from the round before it).
        if (roundId_ > 0) pruneStale(roundId_);
        ++roundId_;
    }
    seen[idx] = roundId_;
}

void GomocupProtocol::ensureRow(int idx) {
    if (idx >= static_cast<int>(currentPVs_.size())) currentPVs_.resize(idx + 1);
    if (pvRound_.size() < currentPVs_.size()) pvRound_.resize(currentPVs_.size(), 0);
    if (pvInfoRound_.size() < currentPVs_.size()) pvInfoRound_.resize(currentPVs_.size(), 0);
}

void GomocupProtocol::pruneStale(int minRound) {
    size_t keep = currentPVs_.size();
    while (keep > 0 && (keep - 1 >= pvRound_.size() || pvRound_[keep - 1] < minRound)) --keep;
    if (keep < currentPVs_.size()) {
        currentPVs_.resize(keep);
        pvRound_.resize(std::min(pvRound_.size(), keep));
        pvInfoRound_.resize(std::min(pvInfoRound_.size(), keep));
    }
    for (auto &kv : overlay_.cells) {
        if (kv.second.tag.empty()) continue;
        auto it = tagRound_.find(kv.first);
        if (it == tagRound_.end() || it->second < minRound) {
            kv.second.tag.clear();
            kv.second.tagDepth = 0;
        }
    }
}

void GomocupProtocol::stampTag(const PVLine &pv) {
    if (pv.moves.empty() || !pv.moves.front().isValid(boardSize_)) return;
    AnalysisOverlayCell &cell = overlay_.cells[pv.moves.front()];
    cell.tag        = overlayTagText(pv);
    cell.tagDepth   = currentStatus_.depth;
    cell.tagWinrate = pv.mateStep > 0 ? 1.0 : (pv.mateStep < 0 ? 0.0 : pv.score);
    tagRound_[pv.moves.front()] = roundId_;
}

void GomocupProtocol::commitMessagePV(int idx, PVLine pv, MsgKind kind) {
    if (idx < 0 || idx >= kMaxPVCount) {
        signal_log.emit(EngineMessageType::Error,
                         "GomocupProtocol: rejected out-of-range PV index " + std::to_string(idx));
        return;
    }

    // Which lines open a round (STATE-03 — the list must still shrink when a
    // later round reports fewer PVs):
    //  - a ranked line ("(n) ..." / "multipv n ...") is a real per-PV report;
    //  - the per-depth "Depth ..." summary repeats PV #1 AFTER the ranked list
    //    in multi-PV NORMAL mode, but is the ONLY per-depth line in single-PV
    //    mode — so it counts as a report only when no ranked line already
    //    reported PV #1 in this round;
    //  - the end-of-search "Bestline ..." never opens a round.
    if (kind == MsgKind::Ranked) {
        beginReport(PvSource::Message, idx);
        if (idx == 0) rankedRound_ = roundId_;
    } else if (kind == MsgKind::DepthSummary) {
        if (roundId_ == 0 || rankedRound_ != roundId_) beginReport(PvSource::Message, 0);
    } else if (roundId_ == 0) {
        beginReport(PvSource::Message, 0);
    }

    ensureRow(idx);
    PVLine &row = currentPVs_[idx];
    if (pvInfoRound_[idx] == roundId_) {
        // The INFO stream already wrote this row for this round and is the
        // better source (engine winrate, per-move nodes). Re-writing it from
        // the MESSAGE text made the row's numbers alternate between the two
        // every round. Only the final Bestline may replace the move list (the
        // engine deliberately prints a longer line there).
        if (kind == MsgKind::Bestline || row.moves.empty()) row.moves = std::move(pv.moves);
    } else {
        pv.pvIndex = idx + 1;
        row = std::move(pv);
    }
    pvRound_[idx] = roundId_;

    if (idx == 0 && !row.moves.empty()) currentStatus_.bestMove = row.moves.front();

    // "All message modes": with INFO off (SHOW_DETAIL 0/1) or an engine that
    // has no INFO stream, the MESSAGE lines are the only source of board tags.
    stampTag(row);

    signal_analysis.emit(currentPVs_, currentStatus_);
    emitOverlay();
}

static std::string decodeLabel(int val) {
    if (val == -1) return "";
    std::string s;
    for (int i = 3; i >= 0; --i) {
        char c = (val >> (i * 8)) & 0xFF;
        if (c != 0) s.push_back(c);
    }
    return s;
}

void GomocupProtocol::parseDatabase(std::string_view dbLine) {
    const auto words = lex::splitLexemes(dbLine);
    if (!words.empty() && words[0].text == "REFRESH") {
        signal_database_refresh.emit();
        return;
    }
    if (!words.empty() && words[0].text == "DONE") {
        signal_database_done.emit();
        return;
    }

    if (!words.empty() && (words[0].text == "TEXT" || words[0].text == "SAVE" || words[0].text == "LOAD"))
        return; // YXQUERYDATABASEALLT trailer or save progress, logged above

    // Yixin sends row, column, packed label, value, depth, bound, then
    // optionally a comment flag and free text with significant inner spaces.
    std::array<int, 7> fields{};
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i == 6 && words.size() == 6) break;
        auto value = i < words.size() ? lex::parseInt(words[i].text) : std::nullopt;
        if (!value || !std::in_range<int>(*value)) {
            signal_log.emit(EngineMessageType::Error,
                            "GomocupProtocol: malformed DATABASE row '" + std::string{dbLine} + "'");
            return;
        }
        fields[i] = static_cast<int>(*value);
    }

    DatabaseEntry entry;
    entry.pos = {fields[1], fields[0]};
    if (!entry.pos.isValid(boardSize_)) {
        signal_log.emit(EngineMessageType::Error,
                        "GomocupProtocol: rejected out-of-range DATABASE coordinate ("
                        + std::to_string(fields[0]) + "," + std::to_string(fields[1]) + ")");
        return;
    }
    entry.label = decodeLabel(fields[2]);
    entry.value = fields[3];
    entry.depth = fields[4];
    entry.bound = fields[5];
    entry.hasComment = fields[6] != 0;
    if (words.size() > 7) entry.boardText = dbLine.substr(words[7].column);
    signal_database_entry.emit(entry);
}
