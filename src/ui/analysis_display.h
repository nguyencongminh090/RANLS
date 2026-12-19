#pragma once
#include "model/analysis_types.h"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace analysis_display {
inline std::string compact(int64_t n)
{
    for (auto [unit, suffix] : {std::pair{1000000000, "G"}, {1000000, "M"}, {1000, "k"}})
        if (n >= unit)
            return std::to_string(n / unit) + "." + std::to_string(n % unit / (unit / 10)) + suffix;
    return std::to_string(n);
}

inline std::string evaluation(double score, int mate, std::string text)
{
    std::ostringstream percentage;
    percentage << std::fixed << std::setprecision(1) << (score * 100.) << "%";
    if (mate > 0) text = "+M" + std::to_string(mate);
    if (mate < 0) text = "-M" + std::to_string(-int64_t(mate));
    return text.empty() ? percentage.str() : text + " / " + percentage.str();
}

using Ranks = std::map<Coord, std::vector<int>>;
inline Ranks ranks(const std::vector<PVLine> &lines)
{
    Ranks result;
    int slot = 0;
    for (const auto &line : lines) {
        ++slot;
        if (!line.moves.empty())
            result[line.moves.front()].push_back(line.pvIndex > 0 ? line.pvIndex : slot);
    }
    for (auto &[_, ids] : result) std::sort(ids.begin(), ids.end());
    return result;
}

inline std::string rankLabel(const std::vector<int> &ids, bool full)
{
    if (ids.empty()) return {};
    std::string text = "#" + std::to_string(ids.front());
    if (full) {
        for (size_t n = 1; n < ids.size(); ++n) text += ", #" + std::to_string(ids[n]);
    } else if (ids.size() > 1) text += "+" + std::to_string(ids.size() - 1);
    return text;
}
}
