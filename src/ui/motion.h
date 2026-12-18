#pragma once

#include "motion_curve.h"

#include <gtkmm.h>
#include <functional>

namespace motion {

// One frame source per view, declared after the state it drives. The owner
// commits data before calling update(). No idle callbacks or timers survive it.
class Clock {
public:
    Clock(Gtk::Widget &view, std::function<bool(double)> advance, std::function<void()> snap);
    ~Clock();
    Clock(const Clock &) = delete;
    Clock &operator=(const Clock &) = delete;

    void setReduced(bool reduced);
    void update(bool active);
    bool running() const { return tick_ != 0; }

private:
    void stop();
    bool frame(const Glib::RefPtr<Gdk::FrameClock> &clock);

    Gtk::Widget &view_;
    std::function<bool(double)> advance_;
    std::function<void()> snap_;
    Glib::RefPtr<Gtk::Settings> settings_;
    sigc::connection unmap_, changed_;
    guint tick_ = 0;
    gint64 last_ = 0;
    bool reduced_ = false;
};

} // namespace motion
