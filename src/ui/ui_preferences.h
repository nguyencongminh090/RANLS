#pragma once

#include <glibmm/keyfile.h>
#include <filesystem>

namespace ui_preferences {

inline bool reducedMotion(const std::filesystem::path &file)
{
    auto keys = Glib::KeyFile::create();
    try {
        keys->load_from_file(file.string());
        return keys->get_boolean("View", "ReduceMotion");
    } catch (const Glib::Error &) {
        return false;
    }
}

// Keep other UI preferences when the user changes this one. A missing or
// malformed file starts fresh. The toggle still works on read-only installs.
inline bool saveReducedMotion(const std::filesystem::path &file, bool reduced)
{
    auto keys = Glib::KeyFile::create();
    try {
        keys->load_from_file(file.string());
    } catch (const Glib::Error &) {
        keys = Glib::KeyFile::create();
    }
    keys->set_boolean("View", "ReduceMotion", reduced);
    try {
        return keys->save_to_file(file.string());
    } catch (const Glib::Error &) {
        return false;
    }
}

} // namespace ui_preferences
