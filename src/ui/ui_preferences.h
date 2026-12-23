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

struct Layout {
    int width = 1280, height = 800;
    bool maximized = false, analysis = true, logs = false, engineLog = false;
    bool treeCollapsed = false;
    double board = 0, upper = .65, content = .72; // zero board selects responsive defaults
};

inline Layout loadLayout(const std::filesystem::path &file)
{
    Layout result;
    auto keys = Glib::KeyFile::create();
    try {
        keys->load_from_file(file.string());
    } catch (const Glib::Error &) {
        return result;
    }
    auto number = [&](const char *key, double fallback, double low, double high) {
        try {
            double value = keys->get_double("Layout", key);
            if (value >= low && value <= high) return value;
        } catch (const Glib::Error &) {}
        return fallback;
    };
    auto flag = [&](const char *key, bool fallback) {
        try { return keys->get_boolean("Layout", key); }
        catch (const Glib::Error &) { return fallback; }
    };
    result.width = number("Width", result.width, 480, 16384);
    result.height = number("Height", result.height, 360, 16384);
    result.maximized = flag("Maximized", false);
    result.analysis = flag("Analysis", true);
    result.logs = flag("Logs", false);
    result.engineLog = flag("EngineLog", false);
    result.treeCollapsed = flag("TreeCollapsed", false);
    result.board = number("Board", 0, .15, .85);
    result.upper = number("Upper", result.upper, .15, .85);
    result.content = number("Content", result.content, .15, .85);
    return result;
}

inline bool saveLayout(const std::filesystem::path &file, const Layout &layout)
{
    auto keys = Glib::KeyFile::create();
    try {
        keys->load_from_file(file.string());
    } catch (const Glib::Error &) {
        keys = Glib::KeyFile::create();
    }
    keys->set_integer("Layout", "Width", layout.width);
    keys->set_integer("Layout", "Height", layout.height);
    keys->set_boolean("Layout", "Maximized", layout.maximized);
    keys->set_boolean("Layout", "Analysis", layout.analysis);
    keys->set_boolean("Layout", "Logs", layout.logs);
    keys->set_boolean("Layout", "EngineLog", layout.engineLog);
    keys->set_boolean("Layout", "TreeCollapsed", layout.treeCollapsed);
    keys->set_double("Layout", "Board", layout.board);
    keys->set_double("Layout", "Upper", layout.upper);
    keys->set_double("Layout", "Content", layout.content);
    try {
        return keys->save_to_file(file.string());
    } catch (const Glib::Error &) {
        return false;
    }
}

} // namespace ui_preferences
