#pragma once

#include "model/game_state.h"
#include <gtkmm.h>

/// Slot identity survives content updates. Only bound rows own widget state.
class PVView : public Gtk::ScrolledWindow {
public:
    PVView();
    ~PVView() override;

    void update(const std::vector<PVLine> &lines, int size, Stone first = Stone::Black);
    void setCompact(bool compact);
    void retranslate();
    sigc::signal<void(std::vector<Coord>)> signal_pv_hovered;
    sigc::signal<void()> signal_pv_hover_left;

private:
    struct Slot : Glib::Object {
        PVLine line;
        int size = 0;
        Stone first = Stone::Black;
        std::string shared;
        sigc::signal<void()> changed;
    };
    struct Row;
    Row *preview_ = nullptr;
    bool compact_ = false;
    Glib::RefPtr<Gio::ListStore<Slot>> store_ = Gio::ListStore<Slot>::create();
    Gtk::ColumnView view_;
};
