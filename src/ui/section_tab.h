#pragma once

#include <gtkmm.h>

inline void appendSectionTab(Gtk::Box &bar, Gtk::ToggleButton &button, const char *icon,
                             Gtk::Label &label, Gtk::Label *badge = nullptr)
{
    auto *row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    auto *image = Gtk::make_managed<Gtk::Image>();
    image->set_from_icon_name(icon);
    image->set_pixel_size(16);
    row->append(*image);
    row->append(label);
    if (badge) row->append(*badge);
    button.set_child(*row);
    bar.append(button);
}
