#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>

// Whether the engine still owes an answer that is overdue. This is separate
// from the lifecycle state: an engine that is late may be busy with a large
// database, so nothing here says that it has crashed.
struct EngineHealth {
    enum class State { Responsive, Delayed, Unresponsive };
    enum class Request { None, Move, Analysis, Stop, RawSearch, Command };

    State state = State::Responsive;
    Request request = Request::None;
    std::string command;               ///< Name of the profile command, if it is one.
    std::chrono::milliseconds waited{0};
    bool databaseRisk = false;         ///< Killing the engine may lose database changes.
    /// Names one request to one child, and is never used again. An action that
    /// was offered for a request must not hit the next one, or another child.
    uint64_t id = 0;

    bool overdue() const { return state != State::Responsive; }
};

// The deadlines of one outstanding request. The caller supplies monotonic time
// and owns the only timer.
class ReplyWatch {
    using Clock = std::chrono::steady_clock;
    using Ms = std::chrono::milliseconds;

public:
    static constexpr Ms kLongestInterval{30000};

    // An unreported request has no real deadline, such as a search without a
    // time limit. The engine is still asked about it, but it is never late.
    Ms begin(Clock::time_point now, int deadlineMs, bool reported)
    {
        start_ = now;
        interval_ = Ms(std::max(1, deadlineMs));
        reported_ = reported;
        expiries_ = 0;
        ++id_;
        return interval_;
    }

    // Returns the wait until the next check. It doubles up to a fixed limit,
    // so a long stall costs a steady trickle of questions and no more.
    Ms expire()
    {
        expiries_ = std::min(expiries_ + 1, 3);
        interval_ = std::min(interval_, kLongestInterval / 2) * 2;
        return interval_;
    }

    void clear() { expiries_ = 0; reported_ = false; }

    int expiries() const { return expiries_; }
    bool reported() const { return reported_; }
    uint64_t id() const { return id_; }
    Ms waited(Clock::time_point now) const { return std::chrono::duration_cast<Ms>(now - start_); }

    EngineHealth::State state() const
    {
        using enum EngineHealth::State;
        if (!reported_ || !expiries_) return Responsive;
        return expiries_ == 1 ? Delayed : Unresponsive;
    }

private:
    Clock::time_point start_{};
    Ms interval_{0};
    bool reported_ = false;
    int expiries_ = 0;
    uint64_t id_ = 0;
};
