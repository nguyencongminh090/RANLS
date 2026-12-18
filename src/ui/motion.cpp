#include "motion.h"

namespace motion {

Clock::Clock(Gtk::Widget &view, std::function<bool(double)> advance, std::function<void()> snap)
    : view_(view), advance_(std::move(advance)), snap_(std::move(snap)), settings_(view.get_settings())
{
    unmap_ = view_.signal_unmap().connect([this] { stop(); });
    changed_ = settings_->property_gtk_enable_animations().signal_changed().connect([this] {
        if (!settings_->property_gtk_enable_animations().get_value()) stop();
    });
}

Clock::~Clock()
{
    changed_.disconnect();
    unmap_.disconnect();
    if (tick_) view_.remove_tick_callback(tick_);
}

void Clock::stop()
{
    if (!tick_) return;
    view_.remove_tick_callback(tick_);
    tick_ = 0;
    snap_();
}

void Clock::setReduced(bool reduced)
{
    reduced_ = reduced;
    if (reduced_) stop();
}

void Clock::update(bool active)
{
    if (!active) {
        stop();
    } else if (reduced_ || !view_.get_mapped() ||
               !settings_->property_gtk_enable_animations().get_value()) {
        if (tick_) stop();
        else snap_();
    } else if (!tick_) {
        last_ = view_.get_frame_clock()->get_frame_time();
        tick_ = view_.add_tick_callback(sigc::mem_fun(*this, &Clock::frame));
    }
}

bool Clock::frame(const Glib::RefPtr<Gdk::FrameClock> &clock)
{
    const auto now = clock->get_frame_time();
    const double dt = std::max(0.0, (now - last_) / 1e6);
    last_ = now;
    if (!advance_(dt)) tick_ = 0;
    return running();
}

} // namespace motion
