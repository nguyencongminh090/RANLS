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
// Context selects which database later commands reach. Edit and Save change it.
enum class Kind { Search, Query, Config, Command, Context, Edit, Save };

struct Pending {
    Kind kind;
    std::function<void()> run;
    std::string what; // names it in a warning if it is never sent

    bool change() const { return kind == Kind::Edit || kind == Kind::Save; }
};

std::string names(const std::deque<Pending> &work)
{
    std::string out;
    for (const auto &pending : work)
        if (pending.change()) out += (out.empty() ? "" : ", ") + pending.what;
    return out;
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

Kind rawKind(const std::string &verb)
{
    if (verb == "YXSAVEDATABASE") return Kind::Save;
    if (verb == "YXSETDATABASE" || verb == "INFO" || verb == "START" || verb == "RECTSTART")
        return Kind::Context;
    for (const auto *head : {"YXEDIT", "YXDELETEDATABASE", "YXDBMERGE", "YXDBSPLIT", "YXLIBTODB"})
        if (verb.starts_with(head)) return Kind::Edit;
    return Kind::Command;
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
    int replies = 0, wanted = 0;            // answers to ABOUT
    int saves = 0, saved = 0;               // requested and reported done
    std::string failure;
    bool database = false, delivered = false, hadChild = false;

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
    bool databaseEnabled_ = false;  // may be open, still loading or have failed to load
    bool databaseKnown_ = false;    // has answered a query
    bool obsoleteQuery_ = false;
    bool databaseTouched_ = false;  // selected, edited or reported by the engine
    bool databaseDisabled_ = false; // explicitly disabled, as opposed to unknown
    bool loadFailed_ = false;       // a failed switch may leave the old database open
    std::optional<Closing> closing_;
    sigc::connection tick_;
    bool restrictedSupported_ = true;
    bool started_ = false, rapfi_ = false; // what this child has shown so far
    int asked_ = 0, askedBefore_ = 0; // unanswered ABOUTs, and those older than the current request
    int expiries_ = 0;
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
        return wire::search(request.position, count_, allowed_, profile_.generic());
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
        started_ = rapfi_ = false;
        databaseEnabled_ = databaseKnown_ = obsoleteQuery_ = false;
        databaseTouched_ = databaseDisabled_ = loadFailed_ = false;
        asked_ = askedBefore_ = 0;
        rawBlock_.clear();
        protocol_.clearAnalysisState();
        return true;
    }

    void disconnectChild()
    {
        timer_.disconnect();
        connected_ = false;
        operation_ = Operation::Idle;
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
        askedBefore_ = asked_;
        expiries_ = 0;
    }

    void deadline(int ms)
    {
        timer_.disconnect();
        timer_ = Glib::signal_timeout().connect([this, ms] {
            expired(ms);
            return false;
        }, ms);
    }

    // An expired deadline shows that the engine is slow, not that it is lost.
    // It may be allocating its hash or loading a database, and killing it
    // would throw that work and any unsaved edits away.
    void expired(int ms)
    {
        if (!process_.accepting()) return; // its exit is about to be reported
        if (operation_ == Operation::Query) {
            // Late rows cannot place a stone, so just stop waiting for them.
            operation_ = Operation::Idle;
            databaseKnown_ = obsoleteQuery_ = false;
            if (!attach()) return crashed();
            return dispatch();
        }
        ++expiries_;
        const bool draining = operation_ == Operation::Draining;
        const bool stoppable = profile_.capabilities.canStop;
        // Replace a child only to get out of a search that it will not end. A
        // new one would not start any faster, and killing one with a database
        // could cost the file. Rapfi can say whether it still owes a move.
        if (draining && started_ && !databaseEnabled_ &&
            (!stoppable || (expiries_ > 1 && !rapfi_)))
            return replaceChild();
        if (expiries_ == 2) {
            error("Still waiting for the engine. If it is stuck, run !engine reload.");
            if (!connected_) return; // a log observer requested shutdown
        }
        if (rapfi_ || (draining && stoppable)) ask();
        if (connected_) deadline(std::min(ms, 1 << 29) * 2);
    }

    // Nothing tells which request a bare reply from the old child belongs to.
    // Never retry what was already submitted, particularly moves and
    // mutations. Only unsent requests survive a replacement.
    void replaceChild()
    {
        error("Engine reply timed out. Replacing the engine session.");
        if (!connected_) return; // a log observer requested shutdown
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

    // Rapfi works through its input in order and ignores ABOUT while it thinks.
    // Its reply to a question asked after the current request therefore shows
    // that the request is over and no move is owed. An ignored question is
    // never answered, so a reply that could belong to an older one proves
    // nothing. Ask again until it cannot.
    bool answered(const std::string &line)
    {
        if (!asked_ || !line.starts_with("name=")) return false;
        --asked_;
        const bool waiting = operation_ != Operation::Idle;
        if (!askedBefore_) return waiting && rapfi_;
        --askedBefore_;
        if (waiting && asked_ > askedBefore_) ask();
        return false;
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
        for (auto &pending : queued) {
            switch (pending.kind) {
            case Kind::Search:
            case Kind::Query: break;
            case Kind::Command:
                if (!pending.what.empty()) dropped += (dropped.empty() ? "" : ", ") + pending.what;
                break;
            case Kind::Context:
                if (dirty) { // another database may not save this one on the way
                    kept.push_back({Kind::Save, [this] { send({"YXSAVEDATABASE"}); }, "save"});
                    needed = kept.size();
                    dirty = false;
                }
                [[fallthrough]];
            case Kind::Config: kept.push_back(std::move(pending)); break;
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
            if (!rapfi_) return deliver();
            // Rapfi 0.43 can still drop input right after its move. An answer
            // shows that it reads commands again.
            closing_->phase = Phase::Barrier;
            // Old ABOUT replies must not release a pending database switch.
            closing_->wanted = closing_->replies + asked_ + 1;
            closing_->again = now;
            closing_->gap = std::chrono::milliseconds(50);
        }
        const bool answered = closing_->replies >= closing_->wanted;
        if (closing_->phase == Phase::Barrier && answered) return deliver();
        if (closing_->phase == Phase::Confirm && answered) {
            if (closing_->delivered || closing_->saved < closing_->saves) return finishShutdown();
            return deliver();
        }
        if (closing_->phase != Phase::Confirm && rapfi_ && now >= closing_->again) {
            closing_->again = now + closing_->gap;
            closing_->gap *= 2;
            ask();
        }
    }

    // A failed YXSETDATABASE can leave the previous database open. Submit
    // changes only up to the next context boundary, and let Rapfi process
    // the save and the switch before sending anything that depends on them.
    void deliver()
    {
        if (loadFailed_ || !closing_->failure.empty()) return finishShutdown();
        if (closing_->phase != Closing::Phase::Confirm) {
            closing_->phase = Closing::Phase::Confirm;
            stepWithin(closing_->database ? launch_.databaseTimeoutMs : launch_.exitTimeoutMs);
        }
        bool saved = false;
        while (!closing_->work.empty()) {
            if (Clock::now() >= closing_->step) return finishShutdown();
            const auto kind = closing_->work.front().kind;
            if (kind == Kind::Edit && databaseDisabled_) {
                closing_->failure = "The database is disabled";
                return finishShutdown();
            }
            const auto run = closing_->work.front().run;
            run();
            if (!closing_) return; // a write failure already ended this shutdown
            if (!process_.accepting() || !closing_->failure.empty()) return finishShutdown();
            closing_->work.pop_front();
            saved = kind == Kind::Save;
            if (saved) ++closing_->saves;
            if (kind == Kind::Context || kind == Kind::Config || saved) break;
        }
        if (closing_->work.empty()) {
            if (!saved) {
                if (!send({"YXSAVEDATABASE"})) return finishShutdown();
                if (databaseTouched_) ++closing_->saves; // without a database Rapfi says nothing
            }
            closing_->delivered = true;
        }
        if (!rapfi_) return finishShutdown(); // no ordered reply guarantee
        // Old unanswered questions may have been dropped. Send one more
        // than the number that could still reply, before waiting for proof.
        const int stale = asked_;
        closing_->wanted = closing_->replies + stale + 1;
        for (int i = 0; i <= stale && closing_; ++i) ask();
    }

    // Replies are still needed while closing, but nothing may reach the board,
    // the database views or an extension any more.
    void observe(const std::string &line)
    {
        const bool confirming = closing_->phase == Closing::Phase::Confirm;
        // Rapfi 0.43 reports a save after failing to open the file for it.
        const bool bad = line.starts_with("ERROR") || line.starts_with("MESSAGE DATABASE SAVE FAILED") ||
                         line.starts_with("MESSAGE DATABASE LOAD FAILED");
        if (bad && closing_->failure.empty())
            closing_->failure = std::string(closing_->saves > closing_->saved ?
                "The engine reported a database save error: " : "Engine error: ") + line;
        if (line.starts_with("name=")) ++closing_->replies;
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
        if (!closing.failure.empty()) add(closing.failure);
        else if (unsent.empty() && closing.database && !profile_.generic() &&
                 !(rapfi_ && closing.confirmed()))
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
            if (closing.phase != Closing::Phase::Confirm && !profile_.generic())
                last.push_back("YXSAVEDATABASE");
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
        const bool saving = closing.database && !(rapfi_ && closing.confirmed());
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
        if (lines.empty() || !process_.accepting()) return false;
        for (const auto &line : lines) {
            if (line.empty() || line.find_first_of("\r\n\0", 0, 3) != line.npos) {
                if (closing_) closing_->failure = "Invalid engine command line";
                else error("Invalid engine command line");
                return false;
            }
        }
        auto head = lines.front().substr(0, 32); // typed commands may be lower case
        std::ranges::transform(head, head.begin(), [](char c) { return g_ascii_toupper(c); });
        for (const auto &line : lines) {
            if (auto enabled = databaseSetting(line)) {
                databaseTouched_ = *enabled;
                databaseDisabled_ = !*enabled;
            }
        }
        if (head.starts_with("YXSETDATABASE")) databaseDisabled_ = false;
        if (head.starts_with("YXSETDATABASE") || head.starts_with("YXEDIT") ||
            head.starts_with("YXDELETEDATABASE")) databaseTouched_ = true;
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
        if (line.starts_with("MESSAGE Rapfi 0.43.") || line.starts_with("name=\"Rapfi\", version=\"0.43."))
            restrictedSupported_ = false;
        rapfi_ = rapfi_ || line.starts_with("MESSAGE Rapfi ") || line.starts_with("name=\"Rapfi\"");
        // Free text can come from a child that is still loading. Anything
        // else, such as the OK for START, shows that it reads its input.
        started_ = started_ || rapfi_ || !(line.starts_with("MESSAGE") || line.starts_with("DEBUG"));
        const auto previous = operation_;
        const bool searching = previous == Operation::Search;
        const bool released = answered(line);
        if (!connected_) return;
        if (released && !attach()) return crashed();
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
        const bool complete = released || (legacy_
            ? delivered_ && gomo::isTerminal(*delivered_) &&
                            !std::holds_alternative<gomo::ErrorEvent>(*delivered_)
            : engine_->state() == gomo::EngineState::Ready);
        const bool validMove = searching && complete && delivered_ &&
                               std::holds_alternative<gomo::BestMoveEvent>(*delivered_);
        if (complete && previous != Operation::Idle) {
            timer_.disconnect();
            operation_ = Operation::Idle;
            if (delivered_ && gomo::isTerminal(*delivered_)) {
                // A move settles every question that was asked before its search.
                asked_ -= askedBefore_;
                askedBefore_ = 0;
            }
        }
        if (line.starts_with("MESSAGE DATABASE ")) databaseTouched_ = true;
        if (line.starts_with("ERROR Failed to create ") || line.starts_with("MESSAGE DATABASE LOAD FAILED"))
            loadFailed_ = true;
        if (line.starts_with("MESSAGE DATABASE LOAD DONE")) loadFailed_ = false;
        if (closing_) {
            replay_.clear();
            observe(line);
            if (desynced) finishShutdown();
            return;
        }
        if (line == "MESSAGE DATABASE REFRESH") databaseEnabled_ = databaseKnown_ = true;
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
        death_ = process_.signal_process_died.connect([this] { lost(); });
        // Includes what the user or an extension asks. Counting too many only
        // delays a release, missing one could end a live search.
        written_ = process_.signal_line_sent.connect([this](const std::string &line) {
            asked_ += static_cast<int>(std::ranges::count_if(gomo::lex::splitLexemes(line), [](const auto &word) {
                return word.text.size() == 5 && g_ascii_strncasecmp(word.text.data(), "ABOUT", 5) == 0;
            }));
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
        }
        if (!std::exchange(opening_, false)) return false;
        haveProfile_ = true;
        launch_ = config;
        configuration_.clear();
        restrictedSupported_ = true;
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
        if (!connected_ || !process_.accepting()) return finishShutdown();
        timer_.disconnect();
        if (operation_ == Operation::Query) { // late rows are of no use any more
            operation_ = Operation::Idle;
            if (!attach()) return finishShutdown();
        }
        // Only Rapfi drops input while it thinks. Another peer has to finish
        // its search only if something is waiting to be sent after it.
        // A peer that has not named itself yet may be a Rapfi still loading.
        const bool settle = !profile_.generic() && (rapfi_ || closing_->database);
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
        expiries_ = 0;
        deadline(std::clamp(launch_.stopTimeoutMs, 50, 30000));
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
            default: return {Kind::Context, "database switch"};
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
                    deadline(3000);
                }
            } else if (send(std::move(lines)) && (op == Select || op == Enable || op == Disable)) {
                databaseEnabled_ = op != Disable;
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
        // A search is dropped at shutdown without a word, like any other.
        const auto kind = search ? Kind::Command : rawKind(verb);
        enqueue(kind, [this, search, lines = std::exchange(rawBlock_, {})] {
            if (!search) {
                send(lines);
            } else if (send(lines, gomo::Command::Search{})) {
                begin(Operation::RawSearch);
                deadline(30000);
            }
        }, search ? std::string() : verb);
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
                    begin(Operation::Extension);
                    deadline(3000);
                }
            }, name);
            return;
        }
        auto lines = protocol_.generateCustom(name, args, path);
        if (!lines.empty()) enqueue(Kind::Command, [this, lines = std::move(lines)]{ send(lines); }, name);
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
