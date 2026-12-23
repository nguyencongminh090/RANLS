#include "ui/health_bar.h"

#include "i18n/i18n.h"

namespace {
std::string describe(const EngineHealth &health)
{
    switch (health.request) {
        case EngineHealth::Request::Move: return i18n::tr("Waiting for its move");
        case EngineHealth::Request::Analysis: return i18n::tr("Waiting for the analysis to finish");
        case EngineHealth::Request::Stop: return i18n::tr("Waiting for the last search to stop");
        case EngineHealth::Request::RawSearch: return i18n::tr("Waiting for the typed search to finish");
        case EngineHealth::Request::Command:
            return i18n::format(i18n::tr("Waiting for the command %s"), health.command);
        case EngineHealth::Request::None: break;
    }
    return {};
}
}

EngineHealthBar::EngineHealthBar(std::function<EngineHealth()> read)
    : Gtk::Box(Gtk::Orientation::HORIZONTAL, 8)
    , read_(std::move(read))
{
    add_css_class("health-bar");
    set_visible(false);
    for (auto *label : {&title_, &request_, &risk_}) {
        label->set_xalign(0);
        label->set_wrap(true);
        label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    }
    title_.add_css_class("heading");
    waited_.add_css_class("numeric");
    facts_.append(request_);
    facts_.append(waited_);
    text_.append(title_);
    text_.append(facts_);
    text_.append(risk_);
    text_.set_hexpand(true);
    append(text_);
    force_.add_css_class("destructive-action");
    for (auto *button : {&wait_, &reload_, &force_, &options_}) {
        button->set_valign(Gtk::Align::CENTER);
        append(*button);
    }
    wait_.signal_clicked().connect([this] { keepWaiting(); });
    options_.signal_clicked().connect([this] {
        collapsed_ = false;
        sync();
        wait_.grab_focus();
    });
    reload_.signal_clicked().connect([this] { signal_reload.emit(shown_.id); });
    force_.signal_clicked().connect([this] { signal_force_stop.emit(shown_.id); });

    auto keys = Gtk::EventControllerKey::create();
    keys->signal_key_pressed().connect([this](guint key, guint, Gdk::ModifierType) {
        if (key != GDK_KEY_Escape || collapsed_) return false;
        keepWaiting();
        return true;
    }, false);
    add_controller(keys);
}

EngineHealthBar::~EngineHealthBar() { timer_.disconnect(); }

bool EngineHealthBar::hasFocus()
{
    auto *root = get_root();
    auto *focus = root ? root->get_focus() : nullptr;
    return focus && focus->is_ancestor(*this);
}

void EngineHealthBar::keepWaiting()
{
    const bool focused = hasFocus();
    collapsed_ = true;
    sync();
    if (focused) signal_focus_released.emit();
}

void EngineHealthBar::sync()
{
    const auto health = read_();
    // Offer the actions again for another request, and once if this one gets
    // worse. Otherwise a choice to wait stands.
    if (health.id != shown_.id || health.state != shown_.state) collapsed_ = false;
    const bool changed = health.state != shown_.state;
    shown_ = health;

    if (!health.overdue()) {
        timer_.disconnect();
        const bool focused = hasFocus();
        set_visible(false);
        if (focused) signal_focus_released.emit();
        return;
    }

    const bool lost = health.state == EngineHealth::State::Unresponsive;
    if (lost) add_css_class("unresponsive");
    else remove_css_class("unresponsive");
    title_.set_text(lost ? i18n::tr("The engine is not responding")
                         : i18n::tr("The engine is slow to respond"));
    request_.set_text(describe(health));
    const int seconds = static_cast<int>(health.waited.count() / 1000);
    waited_.set_text(seconds < 60 ? i18n::format(i18n::tr("%d s"), seconds)
                                  : i18n::format(i18n::tr("%d min %d s"), seconds / 60, seconds % 60));
    risk_.set_text(i18n::tr("The database may have unsaved changes. Reload engine tries to save them first. "
                            "Force stop can lose them."));
    wait_.set_label(i18n::tr("Continue waiting"));
    reload_.set_label(i18n::tr("Reload engine"));
    force_.set_label(i18n::tr("Force stop"));
    options_.set_label(i18n::tr("Show options"));
    reload_.set_tooltip_text(i18n::tr("Asks the engine to exit and starts it again. This can take a while."));
    force_.set_tooltip_text(i18n::tr("Ends the engine at once, without saving."));

    risk_.set_visible(health.databaseRisk && !collapsed_);
    for (auto *button : {&wait_, &reload_, &force_}) button->set_visible(!collapsed_);
    options_.set_visible(collapsed_);
    set_visible(true);
    if (!timer_.connected())
        timer_ = Glib::signal_timeout().connect_seconds([this] {
            sync();
            return shown_.overdue();
        }, 1);
#if GTK_CHECK_VERSION(4, 14, 0)
    if (changed && get_mapped())
        gtk_accessible_announce(GTK_ACCESSIBLE(gobj()), title_.get_text().c_str(),
                                GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_MEDIUM);
#else
    (void)changed;
#endif
}
