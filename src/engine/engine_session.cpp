#include "engine_session.h"
#include "gio_transport.h"
#include "gomocup_profile.h"
#include "gomocup_protocol.h"
#include "gomocup_record.h"
#include "gomocup_wire.h"
#include "shutdown_deadline.h"

#include <gomo/profile/completion.hpp>
#include <algorithm>
#include <chrono>
#include <deque>
#include <utility>

namespace {

using Result = std::expected<void, gomo::EngineError>;
using Lines = wire::Lines;

enum class Operation { Idle, Search, RawSearch, Draining, Query, Extension };
// Context selects the database that later commands reach. Setting can select
// the rule and board size, and so the records they reach. Edit and Save change
// the database. Mixed selects and edits in one command, so nothing can show in
// between whether the selection worked.
enum class Kind { Search, Query, Config, Command, Setting, Context, Edit, Save, Mixed };

struct Pending {
    Kind kind;
    std::function<void()> run;
    std::string what; // names it in a warning if it is never sent

    bool change() const { return kind == Kind::Edit || kind == Kind::Save || kind == Kind::Mixed; }
};

std::string names(const std::deque<Pending> &work)
{
    std::string out;
    for (const auto &pending : work)
        if (pending.change()) out += (out.empty() ? "" : ", ") + pending.what;
    return out;
}

std::string verbOf(std::string_view line) // typed commands may be lower case
{
    const auto words = gomo::lex::splitLexemes(line);
    std::string verb(words.empty() ? std::string_view() : words.front().text);
    std::ranges::transform(verb, verb.begin(), [](char c) { return g_ascii_toupper(c); });
    return verb;
}

// INFO can appear alone in the console or inside a complete config block.
std::optional<bool> databaseSetting(const std::string &line)
{
    if (g_ascii_strncasecmp(line.c_str(), "INFO", 4)) return {};
    auto words = gomo::lex::splitLexemes(line);
    if (words.size() != 3 || words[1].text.size() != 11 ||
        g_ascii_strncasecmp(words[1].text.data(), "usedatabase", 11)) return {};
    return words[2].text != "0";
}

bool startsSearch(const std::string &verb)
{
    return verb == "BEGIN" || verb == "TURN" || verb == "BOARD" || verb == "YXANALZ" ||
           verb == "YXNBEST" || verb == "SWAP2BOARD";
}

// What a typed or custom command means to a stop. A custom one can send several
// lines, and any of them may touch the database or start a search.
Kind classify(const Lines &lines)
{
    bool select = false, edit = false, save = false, settings = true;
    for (const auto &line : lines) {
        const auto verb = verbOf(line);
        if (startsSearch(verb)) return Kind::Command;
        select |= verb == "YXSETDATABASE" || databaseSetting(line).has_value();
        for (const auto *head : {"YXEDIT", "YXDELETEDATABASE", "YXDBMERGE", "YXDBSPLIT", "YXLIBTODB"})
            edit |= verb.starts_with(head);
        save |= verb == "YXSAVEDATABASE";
        settings &= verb == "INFO" || verb == "START" || verb == "RECTSTART";
    }
    if (select) return edit ? Kind::Mixed : Kind::Context;
    if (edit) return Kind::Edit;
    if (save) return Kind::Save;
    return settings ? Kind::Setting : Kind::Command;
}

using Clock = std::chrono::steady_clock;

// A shutdown that has not sent END yet. Settle ends the current search, Barrier
// waits for the engine to read commands again, and Confirm waits for it to work
// through the retained changes and the save.
struct Closing {
    enum class Phase { Settle, Barrier, Confirm };

    std::function<void()> done;
    std::deque<Pending> work; // not yet sent
    std::string dropped;      // commands that will not be sent at all
    ShutdownDeadline deadline;
    Clock::time_point step, again;
    std::chrono::milliseconds gap{50};
    Phase phase = Phase::Settle;
    size_t replies = 0, wanted = 0;         // answers to ABOUT
    int saves = 0, saved = 0;               // requested and reported done
    std::string failure;
    bool database = false, delivered = false, hadChild = false;
    bool unsaved = true; // no save was sent since the stop began or the last edit

    explicit Closing(int ms) : deadline(Clock::now(), ms) {}

    bool confirmed() const
    {
        return delivered && failure.empty() && replies >= wanted && saved >= saves;
    }
};

class Session final : public EngineSession, private gomo::EventSink {
    EngineProcess &process_;
    GomocupProtocol protocol_;
    sigc::connection input_, diagnostic_, death_, written_, timer_;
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
    bool databaseKnown_ = false;    // has answered a query
    bool obsoleteQuery_ = false;
    bool databaseTouched_ = false;  // selected, edited or reported by the engine
    bool databaseRisk_ = false;     // the same, but never cleared for this child
    bool databaseDisabled_ = false; // explicitly disabled, as opposed to unknown
    bool loadFailed_ = false;       // the last switch failed and may leave the old database open
    bool switching_ = false;        // the last file named to the engine was for a switch
    bool mayHaveStones_ = false;    // this process got more than its settings
    std::optional<Closing> closing_;
    sigc::connection tick_;
    wire::RecoveryPolicy recovery_{profile_};
    ReplyWatch watch_;
    std::pair<EngineHealth::State, uint64_t> published_{};
    std::string commandName_; // of the profile command that is running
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
    // A stop completion can run after this session is gone.
    std::shared_ptr<void> alive_ = std::make_shared<int>(0);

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
        auto lines = wire::search(request.position, count_, allowed_, profile_.generic());
        // BEGIN needs an empty board, but the engine never hears of an undo.
        // RESTART empties the board and is optional. START should do the same,
        // but the official example engine keeps its stones and only says OK.
        // So send both, with the settings that follow START in a new game.
        if (mayHaveStones_ && lines.front() == "BEGIN") {
            lines.insert(lines.begin(), configuration_.begin(), configuration_.end());
            lines.insert(lines.begin(), "RESTART");
        }
        return lines;
    }

    // Libgomo cannot abandon a request. One that will not be answered is
    // dropped by giving the same child a new adapter.
    bool attach()
    {
        detach();
        if (legacy_) return true;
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
        return engine_->open().has_value();
    }

    void detach()
    {
        engine_.reset(); // closes the listener while transport and sink are still alive
        transport_.reset();
        replay_.clear();
        frameBytes_ = 0;
        record_.reset();
        delivered_.reset();
    }

    bool connectChild()
    {
        if (!process_.start(launch_.enginePath, args_, launch_.engineWorkingDirectory))
            return false;
        if (!attach()) {
            disconnectChild();
            process_.stop();
            return false;
        }
        connected_ = true;
        recovery_ = wire::RecoveryPolicy(profile_);
        databaseKnown_ = obsoleteQuery_ = false;
        databaseTouched_ = databaseRisk_ = databaseDisabled_ = loadFailed_ = switching_ = false;
        mayHaveStones_ = false;
        rawBlock_.clear();
        protocol_.clearAnalysisState();
        return true;
    }

    void disconnectChild()
    {
        connected_ = false;
        idle();
        detach();
    }

    // Changes that never left are lost with the child, so say which.
    void discardQueue()
    {
        const auto lost = names(std::exchange(queue_, {}));
        if (!lost.empty()) error("Database changes were not sent: " + lost);
    }

    void crashed()
    {
        if (!connected_) return;
        if (closing_) return finishShutdown(); // the stop still has to complete
        disconnectChild();
        process_.stop();
        discardQueue();
        if (connected_) return; // a log observer started another child
        signal_crashed.emit();
    }

    // The child is gone and nobody asked for that. Say how before reporting
    // the crash. The pieces that remain are dropped as for any failure.
    void lost()
    {
        if (!connected_) return;
        if (closing_) return finishShutdown();
        const auto exit = process_.lastExit();
        disconnectChild();
        process_.stop();
        discardQueue();
        if (exit) error(describe(*exit));
        if (connected_) return; // a log observer started another child
        signal_crashed.emit();
    }

    void begin(Operation operation)
    {
        operation_ = operation;
        recovery_.begin();
        watch_.clear();
    }

    // Nothing is outstanding any more.
    void idle()
    {
        timer_.disconnect();
        operation_ = Operation::Idle;
        watch_.clear();
    }

    void deadline(std::chrono::milliseconds wait)
    {
        timer_.disconnect();
        timer_ = Glib::signal_timeout().connect([this] {
            expired();
            publishHealth();
            return false;
        }, static_cast<unsigned>(wait.count()));
    }

    // Wait for the reply to the current request. An unreported one is asked
    // about in the same way, but nobody is told that it is late.
    void expectReply(int ms, bool reported = true) { deadline(watch_.begin(Clock::now(), ms, reported)); }

    // How long a search may take before it is late. None without a turn limit.
    std::optional<int> searchDeadline() const
    {
        if (launch_.timeoutTurn <= 0 || launch_.timeoutTurn >= 2147480000) return {};
        return static_cast<int>(launch_.timeoutTurn) + 3000;
    }

    // Called last, when an event has been dealt with completely. An observer
    // can then do anything, including ending this child.
    void publishHealth()
    {
        const auto now = health();
        const std::pair next(now.state, now.id);
        if (std::exchange(published_, next) != next) signal_health_changed.emit();
    }

    // An expired deadline shows that the engine is slow, not that it is lost.
    // It may be allocating its hash or loading a database, and killing it
    // would throw that work and any unsaved edits away.
    void expired()
    {
        if (!process_.accepting()) return; // its exit is about to be reported
        if (operation_ == Operation::Query) {
            // Late rows cannot place a stone, so just stop waiting for them.
            idle();
            databaseKnown_ = obsoleteQuery_ = false;
            if (!attach()) return crashed();
            return dispatch();
        }
        const auto next = watch_.expire();
        const bool draining = operation_ == Operation::Draining;
        const bool stoppable = profile_.capabilities.canStop;
        // A timed-out move, raw search or command stays on this same
        // scheduler. Replacement is reserved for a stopped search.
        if (draining && recovery_.strategy() == wire::RecoveryPolicy::Strategy::RestartAfterTimeout &&
            (!stoppable || watch_.expiries() > 1))
            return replaceChild();
        if (watch_.reported() && watch_.expiries() == 2) {
            error("Still waiting for the engine. If it is stuck, run !engine reload.");
            if (!connected_ || closing_) return; // a log observer requested shutdown
        }
        if (recovery_.ordered()) ask();
        if (connected_ && !closing_) deadline(next);
    }

    // Nothing tells which request a bare reply from the old child belongs to.
    // Never retry what was already submitted, particularly moves and
    // mutations. Only unsent requests survive a replacement.
    void replaceChild()
    {
        error("Engine reply timed out. Replacing the engine session.");
        if (!connected_ || closing_) return; // a log observer requested shutdown
        disconnectChild();
        process_.stop();
        if (!connectChild()) {
            discardQueue();
            signal_crashed.emit();
            return;
        }
        if (!configuration_.empty()) send(configuration_);
        dispatch();
    }

    void ask()
    {
        if (!process_.accepting()) return;
        if (legacy_) send({"ABOUT"});
        else finish(engine_->sendRaw("ABOUT"));
    }

    void dispatch()
    {
        if (dispatching_) return;
        dispatching_ = true;
        while (connected_ && process_.accepting() && operation_ == Operation::Idle && !queue_.empty()) {
            auto task = std::move(queue_.front());
            queue_.pop_front();
            task.run();
        }
        dispatching_ = false;
    }

    void enqueue(Kind kind, std::function<void()> task, std::string what = {})
    {
        Pending pending{kind, std::move(task), std::move(what)};
        // A child on its way out stays connected for its last replies only.
        if (!connected_ || !process_.accepting() || closing_) {
            if (pending.change()) error("Database changes were not sent: " + pending.what);
            return;
        }
        // Only the latest unsent view request is relevant. Never collapse
        // or replay a mutation, even when its following refresh is superseded.
        if (kind == Kind::Search || kind == Kind::Query)
            std::erase_if(queue_, [=](auto &p){ return p.kind == kind; });
        if (kind == Kind::Config && !queue_.empty() && queue_.back().kind == kind)
            queue_.pop_back(); // each one restates every setting
        if (queue_.size() == 64) {
            error("Engine command queue full" +
                  (pending.change() ? ", not sent: " + pending.what : std::string()));
            return;
        }
        queue_.push_back(std::move(pending));
        dispatch();
    }

    // What a shutdown still has to send: the changes, in order, with whatever
    // they depend on. Searches, view queries and other commands are dropped.
    std::deque<Pending> retain(std::deque<Pending> queued, std::string &dropped)
    {
        std::deque<Pending> kept;
        bool dirty = databaseTouched_;
        size_t needed = 0; // up to the last change
        const auto drop = [&dropped](const Pending &pending) {
            if (!pending.what.empty()) dropped += (dropped.empty() ? "" : ", ") + pending.what;
        };
        for (auto &pending : queued) {
            switch (pending.kind) {
            case Kind::Search:
            case Kind::Query: break;
            case Kind::Command: drop(pending); break;
            case Kind::Context:
            case Kind::Mixed:
                if (dirty) { // another database may not save this one on the way
                    kept.push_back({Kind::Save, [this] { send({"YXSAVEDATABASE"}); }, "save"});
                    needed = kept.size();
                    dirty = false;
                }
                [[fallthrough]];
            case Kind::Setting:
            case Kind::Config:
                kept.push_back(std::move(pending));
                if (kept.back().change()) needed = kept.size();
                break;
            case Kind::Edit:
                dirty = true;
                kept.push_back(std::move(pending));
                needed = kept.size();
                break;
            case Kind::Save:
                dirty = false;
                if (kept.empty() || kept.back().kind != Kind::Save) kept.push_back(std::move(pending));
                needed = kept.size();
                break;
            }
        }
        for (size_t i = needed; i < kept.size(); ++i) drop(kept[i]);
        kept.resize(needed);
        return kept;
    }

    void stepWithin(int ms)
    {
        closing_->step = closing_->deadline.limit(Clock::now(), ms);
    }

    void advance()
    {
        using Phase = Closing::Phase;
        if (!closing_) return;
        if (!process_.accepting()) return finishShutdown();
        const auto now = Clock::now();
        if (now >= closing_->step) return finishShutdown();
        if (closing_->phase == Phase::Settle && operation_ == Operation::Idle) {
            if (!recovery_.isRapfi()) return deliver();
            // Rapfi 0.43 can still drop input right after its move. An answer
            // shows that it reads commands again.
            closing_->phase = Phase::Barrier;
            // Old ABOUT replies must not release a pending database switch.
            closing_->wanted = closing_->replies + recovery_.outstanding() + 1;
            closing_->again = now;
            closing_->gap = std::chrono::milliseconds(50);
        }
        const bool answered = closing_->replies >= closing_->wanted;
        if (closing_->phase == Phase::Barrier && answered) return deliver();
        if (closing_->phase == Phase::Confirm && answered) {
            if (closing_->delivered || closing_->saved < closing_->saves) return finishShutdown();
            return deliver();
        }
        // Only a verified peer can end its search with an answer. Any other
        // Rapfi is asked once its move is in, to see that it reads again.
        const bool asking = closing_->phase == Phase::Settle ? recovery_.ordered()
            : closing_->phase == Phase::Barrier && recovery_.isRapfi();
        if (asking && now >= closing_->again) {
            closing_->again = now + closing_->gap;
            closing_->gap *= 2;
            ask();
        }
    }

    // A failed YXSETDATABASE can leave the previous database open. Submit
    // changes only up to the next context boundary, and let Rapfi process
    // the save and the switch before sending anything that depends on them.
    // Another engine cannot show that a switch worked, so its changes go out
    // together and end before the first switch.
    void deliver()
    {
        const bool rapfi = recovery_.isRapfi();
        if (!closing_->failure.empty()) return finishShutdown();
        if (closing_->phase != Closing::Phase::Confirm) {
            closing_->phase = Closing::Phase::Confirm;
            stepWithin(closing_->database ? launch_.databaseTimeoutMs : launch_.exitTimeoutMs);
        }
        while (!closing_->work.empty()) {
            if (Clock::now() >= closing_->step) return finishShutdown();
            const auto kind = closing_->work.front().kind;
            if (kind == Kind::Mixed || (kind == Kind::Context && !rapfi)) return finishShutdown();
            if (kind == Kind::Edit && (databaseDisabled_ || loadFailed_)) {
                closing_->failure = databaseDisabled_ ? "The database is disabled"
                                                      : "The last database could not be opened";
                return finishShutdown();
            }
            const auto run = closing_->work.front().run;
            run();
            if (!closing_) return; // a write failure already ended this shutdown
            if (!process_.accepting() || !closing_->failure.empty()) return finishShutdown();
            closing_->work.pop_front();
            if (kind == Kind::Edit) closing_->unsaved = true;
            if (kind == Kind::Save) {
                closing_->unsaved = false;
                ++closing_->saves;
            }
            if (rapfi && kind != Kind::Edit) break;
        }
        if (closing_->work.empty()) {
            if (closing_->unsaved) {
                if (!send({"YXSAVEDATABASE"})) return finishShutdown();
                closing_->unsaved = false;
                if (databaseTouched_) ++closing_->saves; // without a database Rapfi says nothing
            }
            closing_->delivered = true;
        }
        if (!rapfi) return finishShutdown(); // no ordered reply guarantee
        // Old unanswered questions may have been dropped. Send one more
        // than the number that could still reply, before waiting for proof.
        const auto stale = recovery_.outstanding();
        closing_->wanted = closing_->replies + stale + 1;
        for (size_t i = 0; i <= stale && closing_; ++i) ask();
    }

    // Replies are still needed while closing, but nothing may reach the board,
    // the database views or an extension any more.
    void observe(const std::string &line, bool about)
    {
        const bool confirming = closing_->phase == Closing::Phase::Confirm;
        // Rapfi 0.43 reports a save after failing to open the file for it.
        const bool bad = line.starts_with("ERROR") || line.starts_with("MESSAGE DATABASE SAVE FAILED") ||
                         line.starts_with("MESSAGE DATABASE LOAD FAILED");
        if (bad && closing_->failure.empty())
            closing_->failure = std::string(closing_->saves > closing_->saved ?
                "The engine reported a database save error: " : "Engine error: ") + line;
        if (about) ++closing_->replies;
        if (confirming && closing_->saved < closing_->saves &&
            line.starts_with("MESSAGE Saved database file")) {
            ++closing_->saved;
            closing_->database = true;
        }
        if (line.starts_with("MESSAGE DATABASE SAVE START")) closing_->database = true;
        // Include the original error in the single final warning.
        protocol_.signal_log.emit(bad ? EngineMessageType::Debug
            : line.starts_with("MESSAGE") ? EngineMessageType::Message : EngineMessageType::Output, line);
        advance();
    }

    std::string unfinished(const Closing &closing) const
    {
        std::string text;
        const auto add = [&](const std::string &part) { text += (text.empty() ? "" : ". ") + part; };
        const auto unsent = names(closing.work);
        if (!unsent.empty()) add("Database changes were not sent: " + unsent);
        if (!closing.dropped.empty()) add("Commands were not sent: " + closing.dropped);
        // Edits that did reach the engine are at risk until a later save is confirmed.
        const bool risk = closing.saves > closing.saved || (closing.unsaved && databaseTouched_);
        if (!closing.failure.empty()) add(closing.failure);
        else if ((unsent.empty() || risk) && closing.database && !profile_.generic() &&
                 !(recovery_.isRapfi() && closing.confirmed()))
            add("The database save was not confirmed by the engine");
        return text;
    }

    // END and the wait for the exit. Also the way out for every failure.
    void finishShutdown()
    {
        if (!closing_) return;
        auto closing = std::move(*closing_);
        closing_.reset();
        tick_.disconnect();
        std::string problem = unfinished(closing);
        bool writeFailed = false;
        if (connected_ && process_.accepting()) {
            Lines last;
            if (closing.unsaved && !profile_.generic()) last.push_back("YXSAVEDATABASE");
            last.push_back(protocol_.generateQuit());
            if (engine_) {
                Result result;
                for (const auto &line : last)
                    if (result) result = engine_->sendRaw(line);
                writeFailed = !transport_->flush(process_, result.has_value());
            } else {
                std::vector<std::string_view> views(last.begin(), last.end());
                writeFailed = !process_.writeLines(views);
            }
            if (writeFailed) problem += std::string(problem.empty() ? "" : ". ") + "Failed to send END";
        }
        disconnectChild();
        const bool saving = closing.database && !(recovery_.isRapfi() && closing.confirmed());
        const int grace = writeFailed ? 0 : closing.deadline.remaining(Clock::now(),
            saving ? launch_.databaseTimeoutMs : launch_.exitTimeoutMs);
        std::weak_ptr<void> guard = alive_;
        process_.stopAsync([this, guard, hadChild = closing.hadChild, problem = std::move(problem),
                            completion = std::move(closing.done)]() mutable {
            if (!guard.expired()) {
                // A clean exit needs no comment. Anything else may have cost data.
                const auto &exit = process_.lastExit();
                if (hadChild && exit && (!exit->clean() || !exit->ioError.empty()) &&
                    exit->forced != EngineExitInfo::Forced::Teardown)
                    problem += (problem.empty() ? "" : ". ") + describe(*exit);
                if (!problem.empty()) error(problem);
            }
            if (completion) completion();
        }, grace);
    }

    bool finish(Result result)
    {
        if (!transport_->flush(process_, result.has_value())) {
            // A child on its way out takes no more input. Its exit reports the
            // loss, and a move it still owes must stay expected.
            if (!process_.accepting()) return false;
            if (closing_) {
                closing_->failure = "Engine write failed during shutdown";
                finishShutdown();
                return false;
            }
            idle();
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
        if (lines.empty() || !process_.accepting()) return false;
        for (const auto &line : lines) {
            if (line.empty() || line.find_first_of("\r\n\0", 0, 3) != line.npos) {
                if (closing_) closing_->failure = "Invalid engine command line";
                else error("Invalid engine command line");
                return false;
            }
        }
        for (const auto &line : lines) {
            const auto verb = verbOf(line);
            if (const auto enabled = databaseSetting(line)) {
                databaseTouched_ = *enabled;
                databaseDisabled_ = !*enabled;
            }
            if (verb == "YXSETDATABASE") databaseDisabled_ = false;
            if (verb == "YXSETDATABASE" || verb.starts_with("YXDB")) switching_ = verb == "YXSETDATABASE";
            if (verb == "YXSETDATABASE" || verb.starts_with("YXEDIT") ||
                verb.starts_with("YXDELETEDATABASE")) databaseTouched_ = true;
        }
        databaseRisk_ |= databaseTouched_;
        if (legacy_) {
            std::vector<std::string_view> views(lines.begin(), lines.end());
            if (process_.writeLines(views)) return true;
            if (closing_) closing_->failure = "Engine write failed during shutdown";
            else error("Engine write failed. Session closed.");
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
        const auto previous = operation_;
        const bool searching = previous == Operation::Search;
        const auto reply = recovery_.observe(line);
        using Reply = wire::RecoveryPolicy::Reply;
        const bool waiting = previous != Operation::Idle && previous != Operation::Query;
        // An earlier question may never be answered, because the engine ignored
        // it or because it was only a word in a comment. Keep asking until the
        // answer cannot belong to it. A peer without ordered replies gets here
        // only if the current profile command sent a question of its own.
        if (waiting && reply == Reply::Older && recovery_.hasLaterProbe()) ask();
        if (!connected_) return;
        // Log a stale ABOUT without letting an extension's completion
        // matcher claim it. A current reply goes through the matcher first.
        if (legacy_ || (previous == Operation::Extension && reply == Reply::Older)) {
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
        const bool matched = legacy_
            ? delivered_ && gomo::isTerminal(*delivered_) &&
                            !std::holds_alternative<gomo::ErrorEvent>(*delivered_)
            : engine_->state() == gomo::EngineState::Ready;
        const bool released = waiting && !matched && recovery_.ordered() && reply == Reply::Current;
        if (released && !attach()) return crashed();
        const bool complete = matched || released;
        const bool validMove = searching && complete && delivered_ &&
                               std::holds_alternative<gomo::BestMoveEvent>(*delivered_);
        if (complete && previous != Operation::Idle) {
            idle();
            if (delivered_ && std::holds_alternative<gomo::BestMoveEvent>(*delivered_))
                recovery_.moveReceived();
        }
        if (line.starts_with("MESSAGE DATABASE ")) databaseTouched_ = databaseRisk_ = true;
        if (line.starts_with("ERROR Failed to create ") || line.starts_with("MESSAGE DATABASE LOAD FAILED"))
            loadFailed_ = true;
        // Rapfi names each file it opens and says no more about a new one. Any
        // error for it comes before the next answer to ABOUT, and a stop waits
        // for that answer. A merge or split names its file in the same way but
        // selects nothing. Another engine has to report a finished load.
        if (line.starts_with("MESSAGE DATABASE LOAD DONE") ||
            (switching_ && recovery_.isRapfi() && line.starts_with("MESSAGE Opening ") &&
             line.contains(" database at ")))
            loadFailed_ = false;
        if (closing_) {
            replay_.clear();
            observe(line, recovery_.isRapfi() && reply != Reply::None);
            if (desynced) finishShutdown();
            return;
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
        } else if (released && previous == Operation::Extension) {
            error("The engine finished without the reply that its profile expects");
        } else if (searching && !complete && !allowed_.empty() && !recovery_.restrictedSupported()) {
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
        input_ = process_.signal_line_received.connect([this](const auto &line) {
            receive(line);
            publishHealth();
        });
        diagnostic_ = process_.signal_error_received.connect([this](const auto &line) {
            protocol_.signal_log.emit(EngineMessageType::Debug, "stderr: " + line);
        });
        death_ = process_.signal_process_died.connect([this] {
            lost();
            publishHealth();
        });
        written_ = process_.signal_line_sent.connect([this](const std::string &line) {
            recovery_.sent(line);
            const auto verb = verbOf(line);
            mayHaveStones_ |= verb != "START" && verb != "INFO" && verb != "ABOUT";
        });
    }

    ~Session() override
    {
        input_.disconnect();
        diagnostic_.disconnect();
        death_.disconnect();
        written_.disconnect();
        tick_.disconnect();
        closing_.reset();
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
            profile_.fallback = true;
        }
        if (!std::exchange(opening_, false)) return false;
        haveProfile_ = true;
        launch_ = config;
        configuration_.clear();
        return connectChild();
    }

    void shutdown(std::function<void()> completion) override
    {
        opening_ = false;
        rawBlock_.clear();
        Closing closing(launch_.shutdownTimeoutMs);
        closing.done = std::move(completion);
        closing.work = retain(std::exchange(queue_, {}), closing.dropped);
        // A database that went with an earlier child is not this stop's concern.
        closing.database = connected_ && (databaseTouched_ || !closing.work.empty());
        closing.hadChild = process_.isRunning();
        closing_ = std::move(closing);
        publishHealth();
        if (!closing_) return; // an observer already ended the engine
        if (!connected_ || !process_.accepting()) return finishShutdown();
        timer_.disconnect();
        if (operation_ == Operation::Query) { // late rows are of no use any more
            idle();
            if (!attach()) return finishShutdown();
        }
        // Only Rapfi drops input while it thinks. Another peer has to finish
        // its search only if something is waiting to be sent after it.
        // A peer that has not named itself yet may be a Rapfi still loading.
        const bool settle = !profile_.generic() && (recovery_.isRapfi() || closing_->database);
        if (operation_ != Operation::Idle) {
            interrupt(launch_.useYxStop);
            if (!closing_) return; // the stop could not be written
            timer_.disconnect(); // the steps below set the deadlines
        }
        if (!settle) return finishShutdown();
        // A previously submitted load may still block the search and STOP.
        stepWithin(closing_->database ? launch_.databaseTimeoutMs
                                      : std::clamp(launch_.stopTimeoutMs, 50, 30000));
        closing_->again = Clock::now() + closing_->gap;
        tick_ = Glib::signal_timeout().connect([this] {
            advance();
            return true;
        }, 10);
        advance();
    }

    void kill(std::function<void()> completion) override
    {
        opening_ = false;
        rawBlock_.clear();
        disconnectChild();
        discardQueue();
        publishHealth();
        std::weak_ptr<void> guard = alive_;
        process_.stopAsync([this, guard, completion = std::move(completion)] {
            if (!guard.expired())
                if (const auto &exit = process_.lastExit()) error(describe(*exit));
            if (completion) completion();
        }, 0, EngineExitInfo::Forced::User);
    }

    EngineHealth health() const override
    {
        using Request = EngineHealth::Request;
        EngineHealth result;
        // A shutdown has its own deadlines and needs no advice.
        if (!connected_ || closing_) return result;
        switch (operation_) {
        case Operation::Idle:
        case Operation::Query: return result; // a late query is given up by itself
        case Operation::Search: result.request = count_ ? Request::Analysis : Request::Move; break;
        case Operation::RawSearch: result.request = Request::RawSearch; break;
        case Operation::Draining: result.request = Request::Stop; break;
        case Operation::Extension:
            result.request = Request::Command;
            result.command = commandName_;
            break;
        }
        result.state = watch_.state();
        if (!result.overdue()) return result;
        result.waited = watch_.waited(Clock::now());
        result.id = watch_.id();
        // A search can write to an open database too, so an unsaved edit is
        // not the only thing at stake.
        result.databaseRisk = databaseRisk_ ||
            std::ranges::any_of(queue_, [](const auto &pending) { return pending.change(); });
        return result;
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
        const auto kind = std::ranges::any_of(lines, [](auto &line) {
            return databaseSetting(line).has_value();
        }) ? Kind::Context : Kind::Config;
        enqueue(kind, [this, lines = std::move(lines), config] {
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
        if (closing_) return;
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
            if ((count && !caps.analysisCommand) || (!allowed.empty() && !recovery_.restrictedSupported()) ||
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
            begin(Operation::Search);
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
                    idle();
                    error("Engine does not support this rule");
                    return;
                }
                if (!finish(port.startSearch(*position, limits, *this))) return;
            }
            if (!connected_ || operation_ != Operation::Search) return;
            if (const auto limit = searchDeadline()) expectReply(*limit);
            signal_search_started.emit(!count);
        });
    }

    void stopSearch() override
    {
        interrupt(launch_.useYxStop);
        publishHealth();
    }

    void interrupt(bool yx)
    {
        rawBlock_.clear();
        std::erase_if(queue_, [](auto &p){ return p.kind == Kind::Search; });
        if (!connected_ || operation_ == Operation::Draining || operation_ == Operation::Query) return;
        if (!process_.accepting()) {
            // Nothing can be sent, but its buffered move is no longer wanted.
            if (operation_ == Operation::Search) operation_ = Operation::Draining;
            return;
        }
        if (profile_.capabilities.canStop) {
            const auto stop = yx ? "YXSTOP" : protocol_.generateStop();
            if (engine_ && yx && operation_ != Operation::Idle) {
                (void)engine_->requestStop();
                if (!finish({})) return;
            } else if (engine_) {
                if (!finish(engine_->sendRaw(stop))) return;
            } else if (!send({stop})) return;
        }
        if (operation_ == Operation::Idle) return;
        // A profile command keeps its place until it ends or answers.
        if (operation_ != Operation::Extension) operation_ = Operation::Draining;
        expectReply(std::clamp(launch_.stopTimeoutMs, 50, 30000));
    }

    void database(DatabaseOperation op, std::vector<Coord> path, Coord target,
                  std::string text) override
    {
        using enum DatabaseOperation;
        if (profile_.generic()) {
            if (op != Query) error("Database commands require a Yixin peer");
            return;
        }
        const auto [kind, what] = [op]() -> std::pair<Kind, const char *> {
            switch (op) {
            case Query: return {Kind::Query, ""};
            case Label: return {Kind::Edit, "label edit"};
            case Comment: return {Kind::Edit, "comment edit"};
            case Delete: return {Kind::Edit, "delete"};
            case Save: return {Kind::Save, "save"};
            default: return {Kind::Context, ""};
            }
        }();
        enqueue(kind, [this, op, path = std::move(path), target, text = std::move(text)] {
            auto lines = wire::database(op, path, target, text);
            // Rapfi says nothing to a query without an open DB, and opening
            // one can fail silently. Wait for DONE only once a REFRESH has
            // shown that there is a database to answer.
            if (!legacy_ && op == Query && databaseKnown_) {
                if (send(std::move(lines), gomo::Command::Until{[](const auto &event) {
                        return gomo::profile::matchesToken(event, "databaseDone") ||
                               gomo::profile::matchesToken(event, "DATABASE DONE");
                    }})) {
                    begin(Operation::Query);
                    deadline(std::chrono::milliseconds(3000));
                }
            } else if (send(std::move(lines)) && (op == Select || op == Enable || op == Disable)) {
                databaseKnown_ = false;
            }
        }, what);
    }

    void raw(std::string line) override
    {
        if (line.find_first_of("\r\n\0", 0, 3) != line.npos || line.size() > 65536) {
            rawBlock_.clear();
            return error("Invalid engine command line");
        }
        auto verb = verbOf(line);
        if (verb.empty()) return error("Empty engine command");
        if (verb == "STOP" || verb == "YXSTOP") {
            const bool active = operation_ == Operation::Search;
            interrupt(verb == "YXSTOP");
            publishHealth();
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
        if (verb == "DONE") verb = verbOf(rawBlock_.front());
        else if (rawBlock_.size() > 1 || verb == "BOARD" || verb == "YXBOARD" ||
                 verb == "YXANALZ" || verb == "YXBLOCK" || verb == "SWAP2BOARD" ||
                 verb == "YXQUERYDATABASEALLT" || verb == "YXDELETEDATABASEONE" ||
                 verb == "YXEDITTEXTDATABASE" || verb == "YXEDITLABELDATABASE") return;
        const bool search = startsSearch(verb);
        const auto kind = classify({rawBlock_.front()}); // the rest is its data, maybe free text
        // A stop drops searches, and switches or settings that no edit needs, without a word.
        const bool quiet = search || kind == Kind::Context || kind == Kind::Setting;
        enqueue(kind, [this, search, lines = std::exchange(rawBlock_, {})] {
            if (!search) {
                send(lines);
            } else if (send(lines, gomo::Command::Search{})) {
                begin(Operation::RawSearch);
                // Without a turn limit it may think for as long as it likes.
                const auto limit = searchDeadline();
                expectReply(std::max(30000, limit.value_or(0)), limit.has_value());
            }
        }, quiet ? std::string() : verb);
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
            const auto kind = classify(gomo::commandLines(*command));
            enqueue(kind, [this, name, command = std::move(*command)] {
                using gomo::Command;
                // A stop does not wait for the reply that the profile names.
                const auto completion = closing_ ? Command::Completion(Command::None{}) : command.completion;
                const bool wait = !std::holds_alternative<Command::None>(completion);
                // Snapshot earlier questions before this command can send
                // an ABOUT of its own.
                if (wait) {
                    begin(Operation::Extension);
                    commandName_ = name;
                }
                if (!send(gomo::commandLines(command), completion)) {
                    if (wait) idle();
                    return;
                }
                if (wait && connected_ && !closing_) expectReply(3000);
            }, name);
            return;
        }
        auto lines = protocol_.generateCustom(name, args, path);
        if (lines.empty()) return;
        const auto kind = classify(lines);
        enqueue(kind, [this, lines = std::move(lines)] { send(lines); }, name);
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
