#pragma once

#include <giomm.h>
#include <glibmm.h>
#include <sigc++/sigc++.h>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// How one child ended: what the OS reported, and what the GUI had done to it.
struct EngineExitInfo {
    /// Why the GUI asked the OS to terminate the child. A request alone does
    /// not show that it is what ended the child; see the status below.
    enum class Forced { None, Teardown, StopTimeout, TransportFailure, User };

    bool requested = false;      ///< The GUI was shutting the child down.
    Forced forced = Forced::None;
    std::string ioError;         ///< First I/O error. A plain EOF is not one.
    std::optional<int> exitCode; ///< Set if the child exited by itself.
    std::optional<int> termSignal; ///< Set if a signal ended it (POSIX only).
    std::string waitError;       ///< Set instead of a status if the wait failed.

    /// Exited with code 0 without the GUI having to force it.
    bool clean() const { return forced == Forced::None && exitCode == 0; }
};

/// One log line saying how the child ended.
std::string describe(const EngineExitInfo &exit);

/// Manages the engine subprocess and I/O.
/// Uses asynchronous I/O to avoid blocking the GTK main loop.
class EngineProcess {
public:
    EngineProcess();
    ~EngineProcess();

    /// Spawn the engine process. Returns false on failure.
    bool start(const std::string &enginePath,
               const std::vector<std::string> &arguments = {},
               const std::string &workingDirectory = {});

    /// Immediately force-kill the process with no waiting, no g_usleep, and no
    /// g_main_context_iteration pumping. Safe to call with no main loop
    /// available (e.g. from a destructor). Used for teardown, not for the
    /// user-initiated "Stop" path — see stopAsync() for that.
    void stop();

    static constexpr int kExitGraceMs = 2000;

    /// Ask the process to exit and complete asynchronously: stops delivering
    /// its output but keeps reading and discarding it, then waits for the
    /// process to exit naturally up to `graceMs`, force-killing it if that
    /// elapses first. A repeated call joins the same wait and keeps its grace.
    /// `onComplete` runs once, exactly when teardown has actually finished
    /// (never blocks the caller). Requires a running GLib main loop to be
    /// pumped for `onComplete` to ever fire — do not use this from a
    /// destructor.
    /// `reason` is what the exit report gives for a forced end.
    void stopAsync(std::function<void()> onComplete, int graceMs = kExitGraceMs,
                   EngineExitInfo::Forced reason = EngineExitInfo::Forced::StopTimeout);

    /// Accept an entire unit on the owning GLib context. A false return
    /// means nothing was queued. An asynchronous failure closes admission and
    /// gives the child a bounded time to exit.
    bool writeLines(std::span<const std::string_view> lines);

    /// Is there a child whose exit has not been reported yet?
    bool isRunning() const { return child_ != nullptr; }

    /// Can that child still take input? False from the first sign that it is
    /// leaving, which may be a while before its exit is reported.
    bool accepting() const;

    /// The most recently reported exit since the last start().
    const std::optional<EngineExitInfo> &lastExit() const { return lastExit_; }

    /// Test seam: makes the pending OS wait fail.
    void cancelWait();

    /// The OS process ID of the spawned engine, or empty if not running.
    /// ENG-03: exposed for the PDEATHSIG regression test (confirming the
    /// real child PID is gone after the parent is killed) — not used by
    /// any production code path.
    std::string pid() const;

    /// Signal emitted when a line is received from the engine's stdout.
    sigc::signal<void(const std::string&)> signal_line_received;

    /// Signal emitted when a line is received from stderr.
    sigc::signal<void(const std::string&)> signal_error_received;

    /// Synchronous outbound log. Acceptance by the writer is not an ACK.
    sigc::signal<void(const std::string&)> signal_line_sent;

    /// Emitted once when a child is gone without the GUI having asked for it,
    /// after its remaining output. lastExit() says how it ended.
    sigc::signal<void()> signal_process_died;

private:
    struct Pipes;
    struct Child;
    static void force(Child &child, EngineExitInfo::Forced reason);
    void wait(const std::shared_ptr<Child> &child);
    void read(const std::shared_ptr<Child> &child, bool diagnostic);
    void fail(const std::shared_ptr<Child> &child, const std::string &message);
    void finishIfDone(const std::shared_ptr<Child> &child);

    std::shared_ptr<Child> child_, stopping_;
    std::optional<EngineExitInfo> lastExit_;
    // GIO callbacks can outlive the child and its owning controller.
    std::shared_ptr<void> selfGuard_ = std::make_shared<int>(0);
};
