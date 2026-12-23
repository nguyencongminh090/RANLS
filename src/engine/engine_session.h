#pragma once

#include "i_engine_protocol.h"
#include "reply_health.h"
#include <functional>
#include <memory>
#include <vector>

class EngineProcess;

enum class DatabaseOperation { Enable, Disable, Select, Query, Label, Comment, Delete, Save };

// Application-facing, main-context port. The session owns the parser and the
// only wire scheduler. The controller owns user intent and GameState signals.
class EngineSession {
public:
    virtual ~EngineSession() = default;
    virtual IEngineProtocol &protocol() = 0;
    virtual bool open(const EngineConfig &config) = 0;
    virtual void shutdown(std::function<void()> completion) = 0;
    /// End the child at once, without waiting for a reply or a save.
    virtual void kill(std::function<void()> completion) = 0;
    /// Is a reply overdue? Computed for the moment of the call.
    virtual EngineHealth health() const = 0;
    virtual void configure(int size, GameRule rule, const EngineConfig &config) = 0;
    virtual void positionChanged() = 0;

    // Zero PVs means a move. A nonempty list requests restricted analysis.
    virtual void search(std::vector<Coord> path, int pvCount, std::vector<Coord> allowed) = 0;
    virtual void stopSearch() = 0;
    virtual void database(DatabaseOperation op, std::vector<Coord> path,
                          Coord target, std::string text) = 0;
    virtual void raw(std::string line) = 0;
    virtual void custom(const std::string &name, const std::vector<std::string> &args,
                        const std::vector<Coord> &path) = 0;
    virtual std::vector<std::string> commandNames() const = 0;
    virtual std::string commandHelp(const std::string &name) const = 0;

    sigc::signal<void(bool)> signal_search_started; // true for play
    sigc::signal<void()> signal_search_aborted;
    sigc::signal<void()> signal_crashed;
    /// health() became overdue, got worse, moved to another request or recovered.
    sigc::signal<void()> signal_health_changed;
};

std::unique_ptr<EngineSession> makeEngineSession(EngineProcess &process, int boardSize);
