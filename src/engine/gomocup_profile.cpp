#include "gomocup_profile.h"
#include "embedded_profiles.h"
#include "protocol_extension.h"

#include <gomo/profile/completion.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace wire {
namespace gp = gomo::profile;

std::expected<Profile, std::string> Profile::load(const std::string &path,
                                                const std::vector<std::string> &ptc)
{
    using namespace ranls::profiles;
    Profile next;
    auto &defs = next.definitions;
    std::string file = path.empty() ? "rapfi.ext" : path;
    std::string content;
    std::string_view source = rapfi;
    if (path == "gomocup") {
        source = gomocup;
    } else if (!path.empty()) {
        std::ifstream input(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
        if (!input) return std::unexpected(path + ": cannot open engine profile");
        content.assign(std::istreambuf_iterator<char>(input), {});
        source = content;
    }

    gp::LoadChecks checks;
    checks.commandName = [&](std::string_view name) -> std::optional<std::string> {
        if (std::ranges::any_of(name, [](char c) { return c >= 'A' && c <= 'Z'; }))
            return "console command names must be lower-case";
        if (name == "yxanalz" || std::ranges::contains(protoext::builtinCommandNames(), name) ||
            std::ranges::contains(ptc, name))
            return "command collides with a built-in or .ptc command: " + std::string(name);
        return {};
    };
    // A profile consisting solely of extension commands retains existing
    // Rapfi behaviour. A basic peer opts out with analysis=false.
    defs.capabilities.analysisCommand = true;
    auto loaded = gp::load(file, source, defs, checks);
    if (!loaded.errors.empty()) return std::unexpected(loaded.errors.front().message());
    if (!loaded.unknown.empty()) {
        const auto &line = loaded.unknown.front();
        return std::unexpected(gp::LoadError{line.source, "unknown directive: " +
                                            line.words.front().text}.message());
    }
    if (auto errors = gomo::dropGomocupTerminalShapes(defs); !errors.empty())
        return std::unexpected(errors.front().message());
    for (const auto &def : defs.commands) {
        if (!def.until) continue;
        for (const auto &tag : def.until->customTags) {
            auto matches = [&](const auto &shape) {
                return shape.map.target == gp::Target::Custom &&
                       (shape.map.tag.empty() ? shape.name : shape.map.tag) == tag;
            };
            if (!std::ranges::any_of(defs.shapes, matches) && !std::ranges::any_of(defs.frames, matches))
                return std::unexpected(gp::LoadError{def.source, "unknown completion tag: " + tag}.message());
        }
    }
    auto parser = gomo::gomocupProfileParser(defs);
    if (!parser) return std::unexpected(file + ": " + parser.error());
    auto frames = gomo::gomocupProfileFrames(defs);
    if (!frames) return std::unexpected(file + ": " + frames.error());
    auto fatal = gomo::gomocupProfileFatalErrors(defs);
    if (!fatal) return std::unexpected(file + ": " + fatal.error());
    auto encoder = gomo::gomocupProfileRequestEncoder(defs);
    if (!encoder) return std::unexpected(file + ": " + encoder.error());
    next.parser = std::move(*parser);
    next.frames = std::move(*frames);
    next.fatal = std::move(*fatal);
    next.encoder = std::move(*encoder);
    next.capabilities = gomo::gomocupProfileCapabilities(defs);
    return next;
}

std::expected<gomo::Command, std::string>
Profile::command(const gp::CommandDef &def, const std::vector<std::string> &args,
                 const gomo::SearchRequest &request) const
{
    auto invalid = std::unexpected("Invalid arguments for !" + def.name);
    std::vector<gomo::Value> values;
    size_t index = 0;
    for (auto type : def.args) {
        if (index == args.size()) return invalid;
        if (type == gp::ArgType::Coords) {
            std::vector<gomo::Coord> points;
            while (index < args.size()) {
                auto cell = gomo::lex::parseCoord(args[index++]);
                if (!cell) return invalid;
                points.push_back(*cell);
            }
            values.emplace_back(std::move(points));
        } else {
            auto value = gp::fieldValue(type, args[index++]);
            if (!value) return invalid;
            values.push_back(std::move(*value));
        }
    }
    if (index != args.size()) return invalid;
    auto command = gomo::encode::profileCommand(def, values, request);
    if (!command) return invalid;
    if (def.until) {
        command->completion = gp::completion(*def.until, [](const auto &event) {
            return gp::matchesToken(event, "ERROR") || gp::matchesToken(event, "UNKNOWN");
        });
    }
    return std::move(*command);
}
} // namespace wire
