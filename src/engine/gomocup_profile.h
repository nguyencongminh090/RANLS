#pragma once

#include <gomo/gomocup/gomocup_profile.hpp>
#include <expected>

namespace wire {
// Fully compiled in a temporary object before replacing the working profile.
struct Profile {
    gomo::profile::Profile definitions;
    gomo::parse::LineParser parser;
    gomo::GomocupFrames frames;
    gomo::profile::FatalErrorMatcher fatal;
    gomo::RequestEncoder encoder;
    gomo::Capabilities capabilities;

    bool generic() const { return !capabilities.analysisCommand; }
    static std::expected<Profile, std::string> load(const std::string &path,
                                                    const std::vector<std::string> &ptc);
    std::expected<gomo::Command, std::string>
    command(const gomo::profile::CommandDef &def, const std::vector<std::string> &args,
            const gomo::SearchRequest &request) const;
};
} // namespace wire
