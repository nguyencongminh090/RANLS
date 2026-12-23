#pragma once

#include "engine/reply_health.h"

#include <gtkmm.h>

#include <functional>

/// ENG-08: says that the engine is late to answer and offers what to do about
/// it. It never blocks the window or takes the focus, and it goes away by
/// itself once the engine answers.
class EngineHealthBar : public Gtk::Box {
public:
    /// `read` supplies the current health. The bar asks again every second
    /// while it is visible, so the time that it shows stays current.
    explicit EngineHealthBar(std::function<EngineHealth()> read);
    ~EngineHealthBar() override;

    void sync();
    void retranslate() { sync(); }

    /// Both carry the request that was on screen, see EngineHealth::id.
    sigc::signal<void(uint64_t)> signal_reload, signal_force_stop;
    /// The bar or its focused button is going away. Focus belongs elsewhere.
    sigc::signal<void()> signal_focus_released;

private:
    friend struct RanlsEng08Probe;
    void keepWaiting();
    bool hasFocus();

    std::function<EngineHealth()> read_;
    EngineHealth shown_;
    bool collapsed_ = false; ///< The user chose to wait for this request.
    sigc::connection timer_;

    Gtk::Box text_{Gtk::Orientation::VERTICAL, 2}, facts_{Gtk::Orientation::HORIZONTAL, 16};
    Gtk::Label title_, request_, waited_, risk_;
    Gtk::Button wait_, reload_, force_, options_;
};
