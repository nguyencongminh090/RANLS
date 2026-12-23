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

    bool fallback = false; // this launch rejected its selected profile

    bool generic() const { return !capabilities.analysisCommand; }
    static std::expected<Profile, std::string> load(const std::string &path,
                                                    const std::vector<std::string> &ptc);
    std::expected<gomo::Command, std::string>
    command(const gomo::profile::CommandDef &def, const std::vector<std::string> &args,
            const gomo::SearchRequest &request) const;
};

// One per child, including when a new libgomo adapter takes over on the
// same pipes. A profile determines which behaviour is possible. Only the
// peer can supply evidence that it actually has that behaviour.
class RecoveryPolicy {
public:
    enum class Strategy { WaitForTerminal, OrderedAboutProbe, RestartAfterTimeout };
    enum class Reply { None, Older, Current };

    explicit RecoveryPolicy(const Profile &profile);
    Strategy strategy() const;
    bool ordered() const { return strategy() == Strategy::OrderedAboutProbe; }
    // It has said so consistently, in any version and with any profile. That
    // is enough to pace the last commands of a shutdown, which starts no new
    // search. It is never enough to give up on a move.
    bool isRapfi() const;
    bool restrictedSupported() const { return restricted_; }
    void sent(std::string_view line);
    void begin() { older_ = outstanding_; }
    Reply observe(std::string_view line);
    void moveReceived();
    size_t outstanding() const { return outstanding_; }
    bool hasLaterProbe() const { return outstanding_ > older_; }

private:
    enum class Peer { Unidentified, Rapfi43, Rapfi44, OtherRapfi, Disposable, Unknown };
    Peer rapfi(std::string_view version);
    void identify(Peer peer);

    Peer peer_ = Peer::Unidentified;
    bool compatible_, accepted_;
    bool started_ = false, restricted_ = true, databasePossible_ = false;
    size_t outstanding_ = 0, older_ = 0;
};
} // namespace wire
