#include "gomocup_profile.h"
#include "embedded_profiles.h"
#include "protocol_extension.h"

#include <gomo/core/record.hpp>
#include <gomo/profile/completion.hpp>
#include <glib.h>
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

RecoveryPolicy::RecoveryPolicy(const Profile &profile)
    : compatible_(!profile.generic() && profile.capabilities.canStop && !profile.encoder),
      accepted_(!profile.fallback)
{}

RecoveryPolicy::Strategy RecoveryPolicy::strategy() const
{
    if (accepted_) {
        if (compatible_ && (peer_ == Peer::Rapfi43 || peer_ == Peer::Rapfi44))
            return Strategy::OrderedAboutProbe;
        if (peer_ == Peer::Disposable && started_ && !databasePossible_)
            return Strategy::RestartAfterTimeout;
    }
    return Strategy::WaitForTerminal;
}

bool RecoveryPolicy::isRapfi() const
{
    return peer_ == Peer::Rapfi43 || peer_ == Peer::Rapfi44 || peer_ == Peer::OtherRapfi;
}

RecoveryPolicy::Peer RecoveryPolicy::rapfi(std::string_view version)
{
    // Restricted analysis is absent across 0.43.x. Ordering was checked only
    // on the releases below. All of them append a parenthesized build string.
    if (version.starts_with("0.43.")) restricted_ = false;
    const auto suffix = version.find(" (");
    if (suffix != version.npos && version.ends_with(')')) version = version.substr(0, suffix);
    if (version == "0.43.01" || version == "0.43.02") return Peer::Rapfi43;
    if (version == "0.44.01") return Peer::Rapfi44;
    return Peer::OtherRapfi;
}

void RecoveryPolicy::identify(Peer peer)
{
    // Conflicting evidence stays ambiguous for the lifetime of the child.
    if (peer_ == Peer::Unidentified) peer_ = peer;
    else if (peer_ != peer) peer_ = Peer::Unknown;
}

void RecoveryPolicy::sent(std::string_view line)
{
    const auto words = gomo::lex::splitLexemes(line);
    const auto matches = [](std::string_view word, std::string_view expected) {
        return word.size() == expected.size() &&
               g_ascii_strncasecmp(word.data(), expected.data(), word.size()) == 0;
    };
    // A failed switch, disable or edit may leave a database open. Keep
    // that possibility for the rest of this child, even without a REFRESH.
    if (!words.empty() && !databasePossible_) {
        auto verb = std::string(words.front().text);
        std::ranges::transform(verb, verb.begin(), [](char c) { return g_ascii_toupper(c); });
        databasePossible_ = verb.contains("DATABASE") || verb.starts_with("YXDB") ||
            verb == "YXLIBTODB" || (verb == "INFO" && words.size() >= 2 &&
                                    matches(words[1].text, "usedatabase"));
    }
    // Count on admission, including raw, profile and .ptc writes. An extra
    // question can only delay release. Missing one can end a live search.
    for (auto word : words)
        if (matches(word.text, "ABOUT")) ++outstanding_;
}

RecoveryPolicy::Reply RecoveryPolicy::observe(std::string_view line)
{
    constexpr std::string_view banner = "MESSAGE Rapfi ";
    if (line == "OK") started_ = true;
    if (line.starts_with("MESSAGE DATABASE ") || line.starts_with("MESSAGE Saved database file") ||
        line.starts_with("ERROR Failed to create ")) databasePossible_ = true;
    // Only the explicitly marked disposable peer used by PROTO-04 and
    // PROTO-11 is eligible. The banner alone does not prove it reads input.
    if (line == "MESSAGE RANLS disposable 1 (fixture)") identify(Peer::Disposable);
    if (line.starts_with(banner)) identify(rapfi(line.substr(banner.size())));
    if (!line.starts_with("name=")) return Reply::None;

    // Keep both fields so duplicate names or versions cannot overwrite
    // conflicting evidence. No unsolicited reply can establish ordering.
    static const gomo::grammar::RecordSpec about{
        .pairs = gomo::grammar::PairForm::Equals, .delimiter = ",",
        .keys = {{"name"}, {"version"}}};
    auto record = gomo::grammar::readRecord(about, line);
    Peer peer = Peer::Unknown;
    if (record && record->fields.size() == 2 && record->find("name") &&
        record->find("name")->text == "Rapfi" && record->find("version"))
        peer = rapfi(record->find("version")->text);
    if (outstanding_ || peer_ != Peer::Unidentified || peer == Peer::Unknown) identify(peer);
    // Even a peer without ordered recovery can have an explicit profile
    // command waiting for its own ABOUT. Its older replies are still stale.
    if (!outstanding_ || !record || !record->find("name")) return Reply::None;

    --outstanding_;
    if (!older_) return Reply::Current;
    --older_;
    return Reply::Older;
}

void RecoveryPolicy::moveReceived()
{
    // An ordered move settles probes from before the search. A probe
    // issued during it could still answer after the move.
    if (ordered()) outstanding_ -= older_;
    older_ = 0;
}
} // namespace wire
