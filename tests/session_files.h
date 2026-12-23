#pragma once

#include <filesystem>
#include <glib.h>
#include <string>
#include <stdexcept>

namespace session_test {
inline std::string utf8(const std::filesystem::path &path)
{
    const auto name = path.u8string();
    return std::string(name.begin(), name.end());
}

// Keep fixtures isolated even if another build runs the same test concurrently.
struct Files {
    std::filesystem::path dir;

    Files()
    {
        char *name = g_dir_make_tmp("ranls-proto11-XXXXXX", nullptr);
        if (!name) throw std::runtime_error("cannot create temporary session directory");
        dir = std::u8string(name, name + std::char_traits<char>::length(name));
        g_free(name);
    }

    ~Files()
    {
        std::error_code ignored;
        std::filesystem::remove_all(dir, ignored);
    }
};
}
