#pragma once
#include <gomo/core/search_event.hpp>

// The upstream event doesn't carry Rapfi selective depth or speed. Preserve
// those alongside the typed reply instead of parsing a second raw stream.
struct GomocupRecord {
    gomo::SearchEvent event;
    std::optional<int> selDepth;
    std::optional<int64_t> nps;
    bool draw = false;
    bool mapped = false;
    bool replayed = false; // raw line was already logged when the frame opened

    static GomocupRecord decode(std::string_view line, int boardSize);
};
