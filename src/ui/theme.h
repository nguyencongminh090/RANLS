#pragma once

#include "model/config.h"

#include <gtkmm.h>

// CSS owns the palette. Resolve named colors once per paint, outside any
// per-point loops, so a desktop or Settings theme change cannot leave a stale
// palette. A standalone widget without the app stylesheet inherits its ink.
namespace theme {

// UX-06: apply a theme preset through GTK Settings (this build links no
// libadwaita). `System` leaves the GTK/desktop default untouched; Light/Dark
// force a concrete theme.
//
// gtk-application-prefer-dark-theme alone is a no-op on many GTK4 setups
// (it only nudges themes that ship a matching `-dark` variant and honour the
// hint) -- on this machine (KDE/Breeze GTK theme) it does nothing visible.
// Forcing gtk-theme-name to Adwaita / Adwaita-dark is the portable lever:
// Adwaita ships inside GTK itself, so both names always resolve. Safe to
// call at startup and again on every Settings Apply.
inline void apply(AppTheme theme)
{
    auto settings = Gtk::Settings::get_default();
    if (!settings) return;

    if (theme == AppTheme::System) {
        settings->reset_property("gtk-application-prefer-dark-theme");
        settings->reset_property("gtk-theme-name");
        return;
    }

    const bool dark = (theme == AppTheme::Dark);
    settings->property_gtk_application_prefer_dark_theme() = dark;
    settings->property_gtk_theme_name() = dark ? "Adwaita-dark" : "Adwaita";
}

inline Gdk::RGBA color(Gtk::Widget &widget, const char *role)
{
    Gdk::RGBA color;
    if (!widget.get_style_context()->lookup_color(role, color))
        return widget.get_color();
    return color;
}

inline void source(const Cairo::RefPtr<Cairo::Context> &cr, const Gdk::RGBA &color,
                   double opacity = 1.0)
{
    cr->set_source_rgba(color.get_red(), color.get_green(), color.get_blue(),
                        color.get_alpha() * opacity);
}

}  // namespace theme
