#pragma once

#include "engine_session.h"
#include <gomo/gomocup/gomocup_encode.hpp>
#include <iomanip>
#include <sstream>

// Private wire translation. RANLS stores (column,row). The engine speaks
// (row,column). Keep coordinates in that order inside libgomo, including
// position validation, and invert once when a move reaches the application.
namespace wire {
using Lines = std::vector<std::string>;

inline gomo::Coord point(Coord c) { return {c.y, c.x}; }

inline std::optional<gomo::Position> position(int size, const std::vector<Coord> &path)
{
    auto result = gomo::Position::create(size, size);
    if (!result) return {};
    for (auto c : path)
        if (!result->play(point(c))) return {};
    return std::move(*result);
}

inline gomo::Rules rules(GameRule rule)
{
    gomo::Rules result;
    if (rule == GameRule::Standard) result.board = gomo::BoardRule::Standard;
    if (rule == GameRule::Renju) result.board = gomo::BoardRule::Renju;
    return result;
}

inline Lines search(const gomo::Position &pos, int count, const std::vector<Coord> &allowed,
                    bool generic)
{
    if (generic) {
        if (pos.moves().empty()) return {"BEGIN"};
        return gomo::encode::boardBlock("BOARD", pos.moves());
    }

    // Existing Rapfi sessions use absolute stone colours even at odd ply.
    // libgomo's generic boardBlock uses side-to-move relative colours.
    // An empty block asks for the first move. Unlike BEGIN it also works while
    // the engine still has the stones of an earlier position.
    Lines lines{count ? "YXBOARD" : "BOARD"};
    for (auto move : pos.moves()) lines.push_back(gomo::format(move));
    lines.emplace_back("DONE");
    if (!allowed.empty()) {
        lines.emplace_back("YXANALZ");
        for (auto c : allowed) lines.push_back(gomo::lex::formatCoord(point(c)));
        lines.emplace_back("DONE");
    } else if (count) {
        lines.push_back("YXNBEST " + std::to_string(count));
    }
    return lines;
}

inline std::string quoted(const std::string &text)
{
    std::ostringstream out;
    out << std::quoted(text);
    return out.str();
}

inline Lines database(DatabaseOperation op, const std::vector<Coord> &path, Coord target,
                      const std::string &text)
{
    using enum DatabaseOperation;
    Lines lines;
    const auto cell = gomo::lex::formatCoord(point(target));
    switch (op) {
    case Enable: return {"info usedatabase 1"};
    case Disable: return {"info usedatabase 0"};
    // Rapfi reads the entire remainder with getline, including any quotes.
    case Select: return {"YXSETDATABASE " + text};
    case Save: return {"YXSAVEDATABASE"};
    case Query: lines.emplace_back("yxquerydatabaseallt"); break;
    case Label: lines.push_back("YXEDITLABELDATABASE " + cell + " " + text); break;
    case Comment: lines.push_back("YXEDITTEXTDATABASE " + quoted(text)); break;
    case Delete: lines.emplace_back("YXDELETEDATABASEONE"); break;
    }
    // A label annotates a cell at the parent. Text and delete address a
    // record at the child. Database position blocks carry no colour.
    for (auto move : path) lines.push_back(gomo::lex::formatCoord(point(move)));
    if (op == Comment || op == Delete) lines.push_back(cell);
    lines.emplace_back("DONE");
    return lines;
}
} // namespace wire
