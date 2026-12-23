#include "engine_session.h"
#include "gio_transport.h"
#include "gomocup_profile.h"
#include "gomocup_protocol.h"
#include "gomocup_record.h"
#include "gomocup_wire.h"

#include <gomo/profile/completion.hpp>
#include <algorithm>
#include <deque>
#include <utility>

namespace {

using Result = std::expected<void, gomo::EngineError>;
using Lines = wire::Lines;

enum class Operation { Idle, Search, RawSearch, Draining, Query, Extension };
enum class Kind { Search, Query, Config, Command };

struct Pending {
    Kind kind;
    std::function<void()> run;
};

class Session final : public EngineSession, private gomo::EventSink {
    EngineProcess &process_;
    GomocupProtocol protocol_;
    sigc::connection input_, diagnostic_, death_, timer_;
    wire::Profile profile_;
    std::unique_ptr<GioTransport> transport_;
    std::unique_ptr<gomo::GomocupEngine> engine_;
    bool legacy_;
    bool haveProfile_ = false;
    bool connected_ = false;
    bool opening_ = false;
    EngineConfig launch_;
    std::vector<std::string> args_;
    int size_;
    GameRule rule_ = GameRule::Freestyle;
    Lines configuration_, rawBlock_;
    size_t rawBlockBytes_ = 0;
    bool databaseEnabled_ = false;
    std::string database_;
    bool databaseKnown_ = false, obsoleteQuery_ = false;
    bool restrictedSupported_ = true;
    int count_ = 0;
    std::vector<Coord> allowed_;
    std::deque<Pending> queue_;
    bool dispatching_ = false;
    Operation operation_ = Operation::Idle;
    std::optional<GomocupRecord> record_;
    std::string frameLine_;
    std::vector<std::pair<std::string, GomocupRecord>> replay_;
    size_t frameBytes_ = 0;
    bool builtInProfile_ = true;
    std::optional<gomo::SearchEvent> delivered_;

    void error(const std::string &message) { protocol_.signal_log.emit(EngineMessageType::Error, message); }

    gomo::SearchEvent parse(std::string_view line)
    {
        // An interrupted frame makes libgomo replay each buffered line
        // before the terminal line in the very same onLine call. Preserve
        // the records in order so the final update precedes the move.
        if (profile_.frames.toEvent) {
            if (record_) {
                record_->replayed = true;
                replay_.emplace_back(std::move(frameLine_), std::move(*record_));
            }
            frameLine_ = line;
        }
        if (profile_.parser && (!builtInProfile_ || line.starts_with("MESSAGE DATABASE "))) {
            auto event = profile_.parser(line);
            if (!std::holds_alternative<gomo::UnparsedEvent>(event)) {
                record_.emplace();
                record_->mapped = true;
                record_->event = std::move(event);
                return record_->event;
            }
        }
        record_ = GomocupRecord::decode(line, size_);
        return record_->event;
    }

    // Capture owned results only. Publish to application signals after libgomo
    // finishes delivery, so callbacks can submit new work or close the child.
    void onEvent(const gomo::SearchEvent &event) override { delivered_ = event; }

    gomo::EncodedRequest encode(const gomo::SearchRequest &request) const
    {
        if (profile_.encoder && allowed_.empty()) {
            auto input = request;
            input.multiPv = std::max(1, count_);
            return profile_.encoder(input);
        }
        return wire::search(request.position, count_, allowed_, profile_.generic());
    }

    bool connectChild()
    {
        if (!process_.start(launch_.enginePath, args_, launch_.engineWorkingDirectory))
            return false;
        if (!legacy_) {
            transport_ = std::make_unique<GioTransport>();
            auto blocks = gomo::gomocupProfileBlocks(profile_.definitions);
            blocks.heads.insert(blocks.heads.end(), {"YXANALZ", "yxquerydatabaseallt",
                "YXDELETEDATABASEONE"});
            auto frames = profile_.frames;
            if (frames.toEvent) {
                auto map = std::move(frames.toEvent);
                frames.toEvent = [this, map = std::move(map)](const auto &frame) {
                    record_.emplace();
                    record_->mapped = true;
                    record_->event = map(frame);
                    frameBytes_ = 0;
                    return record_->event;
                };
            }
            engine_ = std::make_unique<gomo::GomocupEngine>(
                *transport_, [this](auto line) { return parse(line); },
                [this](const auto &request) { return encode(request); }, std::move(frames),
                std::move(blocks), profile_.capabilities, profile_.definitions.options, profile_.fatal);
            if (!engine_->open()) {
                disconnectChild();
                process_.stop();
                return false;
            }
        }
        connected_ = true;
        obsoleteQuery_ = false;
        rawBlock_.clear();
        protocol_.clearAnalysisState();
        return true;
    }

    void disconnectChild()
    {
        timer_.disconnect();
        connected_ = false;
        operation_ = Operation::Idle;
        engine_.reset(); // closes the listener while transport and sink are still alive
        transport_.reset();
        replay_.clear();
        frameBytes_ = 0;
        record_.reset();
        delivered_.reset();
    }

    void crashed()
    {
        if (!connected_) return;
        disconnectChild();
        queue_.clear();
        process_.stop();
        signal_crashed.emit();
    }

    void deadline(int ms)
    {
        timer_.disconnect();
        timer_ = Glib::signal_timeout().connect([this] {
            // The old peer can no longer identify which request a bare reply
            // belongs to. Never retry what was already submitted, particularly
            // moves and mutations. Only unsent requests survive a replacement.
            const bool interrupted = operation_ == Operation::Search;
            error("Engine reply timed out. Replacing the engine session.");
            if (!connected_) return false; // a log observer requested shutdown
            disconnectChild();
            process_.stop();
            if (!connectChild()) {
                queue_.clear();
                signal_crashed.emit();
                return false;
            }
            if (!configuration_.empty()) send(configuration_);
            if (connected_ && databaseEnabled_) {
                const auto action = database_.empty() ? DatabaseOperation::Enable : DatabaseOperation::Select;
                send(wire::database(action, {}, {}, database_));
            }
            if (interrupted) signal_search_aborted.emit();
            dispatch();
            return false;
        }, ms);
    }

    void dispatch()
    {
        if (dispatching_) return;
        dispatching_ = true;
        while (connected_ && operation_ == Operation::Idle && !queue_.empty()) {
            auto task = std::move(queue_.front());
            queue_.pop_front();
            task.run();
        }
        dispatching_ = false;
    }

    void enqueue(Kind kind, std::function<void()> task)
    {
        if (!connected_) return;
        // Only the latest unsent view request is relevant. Never collapse
        // or replay a mutation, even when its following refresh is superseded.
        if (kind == Kind::Search || kind == Kind::Query)
            std::erase_if(queue_, [=](auto &p){ return p.kind == kind; });
        if (queue_.size() == 64) {
            error("Engine command queue full");
            return;
        }
        queue_.push_back({kind, std::move(task)});
        dispatch();
    }

    bool finish(Result result)
    {
        if (!transport_->flush(process_, result.has_value())) {
            operation_ = Operation::Idle;
            timer_.disconnect();
            if (!result && result.error() == gomo::EngineError::Unsupported)
                error("Unsupported engine request");
            else if (!result && result.error() == gomo::EngineError::Busy)
                error("Engine is busy");
            else {
                error("Engine write failed. Session closed.");
                crashed();
            }
            return false;
        }
        return true;
    }

    bool send(Lines lines, gomo::Command::Completion completion = gomo::Command::None{})
    {
        if (lines.empty()) return false;
        for (const auto &line : lines) {
            if (line.empty() || line.find_first_of("\r\n\0", 0, 3) != line.npos) {
                error("Invalid engine command line");
                return false;
            }
        }
        if (legacy_) {
            std::vector<std::string_view> views(lines.begin(), lines.end());
            if (process_.writeLines(views)) return true;
            error("Engine write failed. Session closed.");
            crashed();
            return false;
        }
        gomo::Command command;
        command.lines = std::move(lines);
        command.completion = std::move(completion);
        gomo::CommandPort &commands = *engine_;
        return finish(commands.execute(command, *this));
    }

    void receive(const std::string &line)
    {
        if (!connected_) return;
        if (line.starts_with("MESSAGE Rapfi 0.43.") || line.starts_with("name=\"Rapfi\", version=\"0.43."))
            restrictedSupported_ = false;
        const auto previous = operation_;
        const bool searching = previous == Operation::Search;
        if (legacy_) {
            record_ = GomocupRecord::decode(line, size_);
            delivered_ = record_->event;
        } else {
            record_.reset();
            delivered_.reset();
            transport_->feed(line);
            if (!record_ && (frameBytes_ += line.size() + 1) > 1024 * 1024) {
                error("Engine profile frame exceeds 1 MiB");
                crashed();
                return;
            }
            if (record_ && gomo::isTerminal(record_->event)) frameBytes_ = 0;
        }

        // None commands and idle banners have no event sink. Preserve their
        // raw log and .ptc replies as well as complete mapped frames.
        GomocupRecord record;
        if (record_) record = std::move(*record_);
        else {
            record.mapped = true;
            if (delivered_) record.event = *delivered_;
            else record.event = gomo::UnparsedEvent{line};
        }
        const bool desynced = engine_ && engine_->state() == gomo::EngineState::Desynced;
        const bool complete = legacy_
            ? delivered_ && gomo::isTerminal(*delivered_) &&
                            !std::holds_alternative<gomo::ErrorEvent>(*delivered_)
            : engine_->state() == gomo::EngineState::Ready;
        const bool validMove = searching && complete && delivered_ &&
                               std::holds_alternative<gomo::BestMoveEvent>(*delivered_);
        if (complete) {
            timer_.disconnect();
            operation_ = Operation::Idle;
        }
        if (line == "MESSAGE DATABASE REFRESH") databaseKnown_ = true;
        const bool showDatabase = !obsoleteQuery_;
        if (line == "MESSAGE DATABASE DONE") obsoleteQuery_ = false;
        if (!replay_.empty()) {
            auto buffered = std::exchange(replay_, {});
            for (const auto &[raw, decoded] : buffered)
                protocol_.receive(raw, decoded, false, showDatabase);
        }
        protocol_.receive(line, record, validMove, showDatabase);
        if (desynced) {
            error("Fatal engine error. Reload the engine to continue.");
            crashed();
            return;
        }
        if (searching && complete && !validMove) {
            const auto *failure = delivered_ ? std::get_if<gomo::ErrorEvent>(&*delivered_) : nullptr;
            error(failure ? failure->message : "Search ended without a move");
            signal_search_aborted.emit();
        } else if (searching && !complete && !allowed_.empty() && !restrictedSupported_) {
            error("This Rapfi version does not support YXANALZ");
            stopSearch();
            signal_search_aborted.emit();
        }
        dispatch();
    }

public:
    Session(EngineProcess &process, int boardSize, bool legacy)
        : process_(process), protocol_(boardSize), legacy_(legacy), size_(boardSize)
    {
        input_ = process_.signal_line_received.connect([this](const auto &line) { receive(line); });
        diagnostic_ = process_.signal_error_received.connect([this](const auto &line) {
            protocol_.signal_log.emit(EngineMessageType::Debug, "stderr: " + line);
        });
        death_ = process_.signal_process_died.connect([this] { crashed(); });
    }

    ~Session() override
    {
        input_.disconnect();
        diagnostic_.disconnect();
        death_.disconnect();
        disconnectChild();
        process_.stop();
    }

    IEngineProtocol &protocol() override { return protocol_; }

    bool open(const EngineConfig &config) override
    {
        try {
            args_ = config.engineArguments.empty() ? Lines{} : Glib::shell_parse_argv(config.engineArguments);
        } catch (const Glib::Error &e) {
            error(e.what());
            return false;
        }
        // The console resolves names case-insensitively, even for older
        // .ptc commands that retain their original spelling in the registry.
        auto reserved = protocol_.customCommandNames();
        for (auto &name : reserved)
            std::ranges::transform(name, name.begin(), [](char c) { return g_ascii_tolower(c); });
        opening_ = true;
        auto next = wire::Profile::load(legacy_ ? "" : config.protocolProfilePath, reserved);
        if (next) {
            profile_ = std::move(*next);
            builtInProfile_ = legacy_ || config.protocolProfilePath.empty();
        } else {
            error("Profile rejected: " + next.error());
            if (!haveProfile_ || launch_.enginePath != config.enginePath) {
                profile_ = wire::Profile::load("", {}).value();
                builtInProfile_ = true;
            } else if (std::ranges::any_of(reserved, [this](const auto &name) {
                           return profile_.definitions.find(name) != nullptr;
                       })) {
                // A newly loaded .ptc can conflict with the retained profile.
                protocol_.setExtension(nullptr);
                error("PTC rejected: command collides with the last valid engine profile");
            }
        }
        if (!std::exchange(opening_, false)) return false;
        haveProfile_ = true;
        launch_ = config;
        configuration_.clear();
        database_.clear();
        databaseKnown_ = databaseEnabled_ = false;
        restrictedSupported_ = true;
        return connectChild();
    }

    void shutdown(std::function<void()> completion) override
    {
        opening_ = false;
        queue_.clear();
        if (connected_) {
            if (engine_) {
                if (operation_ == Operation::Search && profile_.capabilities.canStop)
                    (void)engine_->sendRaw(launch_.useYxStop ? "YXSTOP" : protocol_.generateStop());
                if (!profile_.generic()) (void)engine_->sendRaw("YXSAVEDATABASE");
                auto result = engine_->sendRaw(protocol_.generateQuit());
                if (!transport_->flush(process_, result.has_value())) process_.stop();
            } else {
                send({"YXSAVEDATABASE", protocol_.generateQuit()});
            }
        }
        disconnectChild();
        process_.stopAsync(std::move(completion));
    }

    void configure(int size, GameRule rule, const EngineConfig &config) override
    {
        size_ = size;
        rule_ = rule;
        auto lines = protocol_.generateStart(size);
        if (!connected_) return;
        if (profile_.generic()) {
            lines.erase(lines.begin()); // YXSHOWINFO
            lines.push_back("INFO timeout_turn " + std::to_string(config.timeoutTurn));
            lines.push_back("INFO timeout_match " + std::to_string(config.timeoutMatch));
        } else {
            auto options = protocol_.generateConfig(config);
            lines.insert(lines.end(), options.begin(), options.end());
        }
        auto rules = protocol_.generateRule(rule);
        lines.insert(lines.end(), rules.begin(), rules.end());
        enqueue(Kind::Config, [this, lines = std::move(lines), config] {
            if (send(lines)) {
                configuration_ = lines;
                launch_.timeoutTurn = config.timeoutTurn;
                launch_.timeoutMatch = config.timeoutMatch;
                launch_.maxNodes = config.maxNodes;
                launch_.maxDepth = config.maxDepth;
            }
        });
    }

    void positionChanged() override
    {
        protocol_.clearAnalysisState();
        std::erase_if(queue_, [](auto &p){ return p.kind == Kind::Search || p.kind == Kind::Query; });
        if (operation_ == Operation::Query) obsoleteQuery_ = true;
        if (operation_ == Operation::Search) {
            stopSearch();
            signal_search_aborted.emit();
        }
    }

    void search(std::vector<Coord> path, int count, std::vector<Coord> allowed) override
    {
        enqueue(Kind::Search, [this, path = std::move(path), count, allowed = std::move(allowed)] {
            const auto &caps = profile_.capabilities;
            if ((count && !caps.analysisCommand) || (!allowed.empty() && !restrictedSupported_) ||
                count < 0 || count > 99 || (caps.maxMultiPv && count > caps.maxMultiPv)) {
                error("Unsupported analysis mode or PV count for this engine");
                return;
            }
            auto position = wire::position(size_, path);
            if (!position || std::ranges::any_of(allowed, [&](Coord c){
                    return !c.isValid(size_) || position->occupied(wire::point(c));
                })) {
                error("Invalid search position or root move");
                return;
            }
            count_ = count;
            allowed_ = allowed;
            protocol_.clearAnalysisState();
            operation_ = Operation::Search;
            if (legacy_) {
                auto lines = !count ? protocol_.generateMoveRequest(path)
                    : allowed.empty() ? protocol_.generateAnalyzeRequest(path, count)
                                      : protocol_.generateAnalyzeMovesRequest(path, allowed);
                if (!send(std::move(lines))) return;
            } else {
                gomo::EnginePort &port = *engine_;
                gomo::Limits limits;
                using Ms = std::chrono::milliseconds;
                if (launch_.timeoutTurn > 0) limits.turnTime = Ms(launch_.timeoutTurn);
                if (launch_.timeoutMatch > 0) limits.matchTime = Ms(launch_.timeoutMatch);
                if (launch_.maxDepth > 0) limits.maxDepth = launch_.maxDepth;
                if (launch_.maxNodes > 0) limits.maxNodes = launch_.maxNodes;
                if (auto set = port.setRules(wire::rules(rule_)); !set) {
                    operation_ = Operation::Idle;
                    error("Engine does not support this rule");
                    return;
                }
                if (!finish(port.startSearch(*position, limits, *this))) return;
            }
            if (!connected_ || operation_ != Operation::Search) return;
            if (launch_.timeoutTurn > 0 && launch_.timeoutTurn < 2147480000)
                deadline(static_cast<int>(launch_.timeoutTurn) + 3000);
            signal_search_started.emit(!count);
        });
    }

    void stopSearch() override { interrupt(launch_.useYxStop); }

    void interrupt(bool yx)
    {
        rawBlock_.clear();
        std::erase_if(queue_, [](auto &p){ return p.kind == Kind::Search; });
        if (!connected_ || operation_ == Operation::Draining) return;
        if (operation_ != Operation::Search && operation_ != Operation::RawSearch &&
            operation_ != Operation::Idle) return;
        if (profile_.capabilities.canStop) {
            const auto stop = yx ? "YXSTOP" : protocol_.generateStop();
            if (engine_ && yx && operation_ != Operation::Idle) {
                (void)engine_->requestStop();
                if (!finish({})) return;
            } else if (engine_) {
                if (!finish(engine_->sendRaw(stop))) return;
            } else if (!send({stop})) return;
        }
        if (operation_ == Operation::Search || operation_ == Operation::RawSearch) {
            operation_ = Operation::Draining;
            deadline(std::clamp(launch_.stopTimeoutMs, 50, 30000));
        }
    }

    void database(DatabaseOperation op, std::vector<Coord> path, Coord target,
                  std::string text) override
    {
        using enum DatabaseOperation;
        if (profile_.generic()) {
            if (op != Query) error("Database commands require a Yixin peer");
            return;
        }
        enqueue(op == Query ? Kind::Query : Kind::Command,
                [this, op, path = std::move(path), target, text = std::move(text)] {
            auto lines = wire::database(op, path, target, text);
            // Rapfi deliberately says nothing to a query without an open DB.
            // Once a selection or REFRESH establishes one, require DONE.
            if (!legacy_ && op == Query && databaseKnown_) {
                operation_ = Operation::Query;
                if (send(std::move(lines), gomo::Command::Until{[](const auto &event) {
                        return gomo::profile::matchesToken(event, "databaseDone") ||
                               gomo::profile::matchesToken(event, "DATABASE DONE");
                    }})) deadline(3000);
                else operation_ = Operation::Idle;
            } else if (send(std::move(lines))) {
                if (op == Select) database_ = text;
                if (op == Select || op == Enable || op == Disable)
                    databaseKnown_ = databaseEnabled_ = op != Disable;
            }
        });
    }

    void raw(std::string line) override
    {
        if (line.find_first_of("\r\n\0", 0, 3) != line.npos || line.size() > 65536) {
            rawBlock_.clear();
            return error("Invalid engine command line");
        }
        const auto head = [](std::string_view text) {
            auto words = gomo::lex::splitLexemes(text);
            std::string verb = words.empty() ? "" : std::string(words.front().text);
            std::ranges::transform(verb, verb.begin(), [](char c) { return g_ascii_toupper(c); });
            return verb;
        };
        auto verb = head(line);
        if (verb.empty()) return error("Empty engine command");
        if (verb == "STOP" || verb == "YXSTOP") {
            const bool active = operation_ == Operation::Search;
            interrupt(verb == "YXSTOP");
            if (active) signal_search_aborted.emit();
            return;
        }
        // Never give an incomplete console block to a live child. It could
        // consume a typed search as board data or leave an orphaned move.
        if (rawBlock_.empty()) rawBlockBytes_ = 0;
        rawBlockBytes_ += line.size() + 1;
        if (rawBlock_.size() >= 1024 || rawBlockBytes_ > 1024 * 1024) {
            rawBlock_.clear();
            return error("Raw command block too long");
        }
        rawBlock_.push_back(std::move(line));
        if (verb == "DONE") verb = head(rawBlock_.front());
        else if (rawBlock_.size() > 1 || verb == "BOARD" || verb == "YXBOARD" ||
                 verb == "YXANALZ" || verb == "YXBLOCK" || verb == "SWAP2BOARD" ||
                 verb == "YXQUERYDATABASEALLT" || verb == "YXDELETEDATABASEONE" ||
                 verb == "YXEDITTEXTDATABASE" || verb == "YXEDITLABELDATABASE") return;
        const bool search = verb == "BEGIN" || verb == "TURN" || verb == "BOARD" ||
                            verb == "YXANALZ" || verb == "YXNBEST" || verb == "SWAP2BOARD";
        enqueue(Kind::Command, [this, search, lines = std::exchange(rawBlock_, {})] {
            if (!search) {
                send(lines);
            } else if (send(lines, gomo::Command::Search{})) {
                operation_ = Operation::RawSearch;
                deadline(30000);
            }
        });
    }

    void custom(const std::string &name, const std::vector<std::string> &args,
                const std::vector<Coord> &path) override
    {
        if (const auto *def = profile_.definitions.find(name)) {
            auto pos = wire::position(size_, path);
            if (!pos) return error("Invalid position for profile command");
            auto command = profile_.command(*def, args, {wire::rules(rule_), *pos});
            if (!command) return error(command.error());
            if (operation_ != Operation::Idle && operation_ != Operation::Draining) {
                if (!def->force || operation_ != Operation::Search) return error("Engine is busy");
                stopSearch();
                signal_search_aborted.emit();
            }
            enqueue(Kind::Command, [this, command = std::move(*command)] {
                const bool wait = !std::holds_alternative<gomo::Command::None>(command.completion);
                if (send(gomo::commandLines(command), command.completion) && wait) {
                    operation_ = Operation::Extension;
                    deadline(3000);
                }
            });
            return;
        }
        auto lines = protocol_.generateCustom(name, args, path);
        if (!lines.empty()) enqueue(Kind::Command, [this, lines = std::move(lines)]{ send(lines); });
    }

    std::vector<std::string> commandNames() const override
    {
        auto names = profile_.definitions.commandNames();
        auto ptc = protocol_.customCommandNames();
        names.insert(names.end(), ptc.begin(), ptc.end());
        return names;
    }

    std::string commandHelp(const std::string &name) const override
    {
        if (const auto *def = profile_.definitions.find(name)) return def->doc;
        return protocol_.customCommandGroup(name);
    }
};
} // namespace

std::unique_ptr<EngineSession> makeEngineSession(EngineProcess &process, int boardSize)
{
    const auto *override = g_getenv("RANLS_ENGINE_BACKEND");
    return std::make_unique<Session>(process, boardSize, override && std::string_view(override) == "legacy");
}
