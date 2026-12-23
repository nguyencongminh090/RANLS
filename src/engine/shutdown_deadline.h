#pragma once

#include <algorithm>
#include <chrono>

// The caller supplies monotonic time, including in tests. No step of shutdown
// can extend the deadline fixed at the original close request.
class ShutdownDeadline {
    using Clock = std::chrono::steady_clock;
    using Ms = std::chrono::milliseconds;
    Clock::time_point end_;

public:
    ShutdownDeadline(Clock::time_point start, int totalMs) : end_(start + Ms(totalMs)) {}

    Clock::time_point limit(Clock::time_point now, int budgetMs) const
    {
        return std::min(end_, now + Ms(budgetMs));
    }

    int remaining(Clock::time_point now, int budgetMs) const
    {
        return static_cast<int>(std::max(Ms::zero(),
            std::chrono::duration_cast<Ms>(limit(now, budgetMs) - now)).count());
    }
};
