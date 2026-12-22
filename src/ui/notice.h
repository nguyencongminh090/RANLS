#pragma once

#include "motion.h"

// A single replaceable confirmation. Engine failures stay in AnalysisPanel
// with their own dismissal control, independent of this timeout.
class Notice : public Gtk::Label {
public:
    Notice()
        : clock_(*this, [this](double dt) {
              const bool active = opacity_.advance(dt);
              paint();
              return active;
          }, [this] { opacity_.snap(); paint(); })
    {
        add_css_class("workspace-notice");
        set_halign(Gtk::Align::CENTER);
        set_valign(Gtk::Align::END);
        set_margin_bottom(16);
        set_can_target(false);
        set_wrap(true);
        set_wrap_mode(Pango::WrapMode::WORD_CHAR);
        set_max_width_chars(46);
        set_lines(3);
        set_ellipsize(Pango::EllipsizeMode::END);
        set_visible(false);
        signal_unmap().connect([this] { dismiss(); });
    }

    ~Notice() override { timeout_.disconnect(); }

    void post(const Glib::ustring &message)
    {
        timeout_.disconnect();
        set_text(message);
        set_visible(true);
        fade(true);
        timeout_ = Glib::signal_timeout().connect([this] {
            fade(false);
            return false;
        }, 3000);
    }

    void dismiss()
    {
        timeout_.disconnect();
        if (get_visible()) fade(false);
    }

    void setReduced(bool reduced) { clock_.setReduced(reduced); }

private:
    void fade(bool show)
    {
        opacity_.to(show ? 1 : 0, show ? motion::noticeOpen : motion::noticeClose);
        clock_.update(opacity_.active());
        paint();
    }

    void paint()
    {
        set_opacity(opacity_.value());
        if (!opacity_.active() && opacity_.value() == 0) set_visible(false);
    }

    sigc::connection timeout_;
    motion::Curve opacity_;
    motion::Clock clock_;
};
