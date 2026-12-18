#pragma once

#include <algorithm>

namespace motion {

// The current Paned, Notebook and text-only engine state stay immediate.
// UIR-03 through UIR-05 can use the same timings as the existing views.
enum class Ease { In, Out };
struct Timing {
    int milliseconds;
    Ease ease = Ease::Out;
};
inline constexpr Timing panelOpen{180}, panelClose{150, Ease::In};
inline constexpr Timing pageChange{150}, engineState{120};
inline constexpr Timing bestMove{160}, graphSample{150}, selection{120};
inline constexpr Timing noticeOpen{150}, noticeClose{120, Ease::In};

// A single scalar track. Reversals start at the last painted value.
class Curve {
public:
    explicit Curve(double initial = 0) : from_(initial), value_(initial), target_(initial) {}

    void to(double target, Timing timing)
    {
        if (target == target_) return;
        from_ = value_;
        target_ = target;
        entering_ = timing.ease == Ease::Out;
        duration_ = timing.milliseconds / 1000.0;
        elapsed_ = 0;
        if (duration_ <= 0) snap();
    }

    // A new coordinate takes over any in-progress emphasis without queuing.
    void pulse(Timing timing)
    {
        if (!active()) *this = Curve(1);
        to(0, timing);
    }

    bool advance(double seconds)
    {
        if (!active()) return false;
        elapsed_ += std::max(0.0, seconds);
        if (elapsed_ >= duration_) {
            snap();
            return false;
        }
        const double t = elapsed_ / duration_;
        const double u = entering_ ? 1 - t : t;
        const double eased = entering_ ? 1 - u * u * u : u * u * u;
        value_ = from_ + (target_ - from_) * eased;
        return active();
    }

    void snap() { value_ = target_; }
    bool active() const { return value_ != target_; }
    double value() const { return value_; }

private:
    double from_, value_, target_;
    double elapsed_ = 0, duration_ = 0;
    bool entering_ = true;
};

} // namespace motion
