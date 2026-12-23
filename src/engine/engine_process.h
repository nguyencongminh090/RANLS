#pragma once

#include <giomm.h>
#include <glibmm.h>
#include <sigc++/sigc++.h>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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

    /// Ask the process to exit and complete asynchronously: cancels pending
    /// reads immediately, then waits for the process to exit naturally (via
    /// Gio::Subprocess::wait_async) up to a grace period, force-killing it if
    /// the grace period elapses first. `onComplete` runs once, exactly when
    /// teardown has actually finished (never blocks the caller). Requires a
    /// running GLib main loop to be pumped for `onComplete` to ever fire —
    /// do not use this from a destructor.
    void stopAsync(std::function<void()> onComplete);

    /// Accept an entire unit on the owning GLib context. A false return
    /// means nothing was queued. An asynchronous failure retires the child.
    bool writeLines(std::span<const std::string_view> lines);
    bool sendLine(std::string_view line) { return writeLines({&line, 1}); }

    /// Is the engine running?
    bool isRunning() const { return running_; }

    /// The OS process ID of the spawned engine, or empty if not running.
    /// ENG-03: exposed for the PDEATHSIG regression test (confirming the
    /// real child PID is gone after the parent is killed) — not used by
    /// any production code path.
    std::string pid() const { return process_ ? std::string(process_->get_identifier()) : std::string(); }

    /// Signal emitted when a line is received from the engine's stdout.
    sigc::signal<void(const std::string&)> signal_line_received;

    /// Signal emitted when a line is received from stderr.
    sigc::signal<void(const std::string&)> signal_error_received;

    /// Synchronous outbound log. Acceptance by the writer is not an ACK.
    sigc::signal<void(const std::string&)> signal_line_sent;

    /// Signal emitted when the process has died.
    sigc::signal<void()> signal_process_died;

private:
    struct Pipes;
    void read(const std::shared_ptr<Pipes> &pipes, bool diagnostic);
    void fail(const std::shared_ptr<Pipes> &pipes, const std::string &message);

    bool running_ = false;
    Glib::RefPtr<Gio::Subprocess> process_, stopping_;
    std::shared_ptr<Pipes> pipes_;
    // GIO callbacks can outlive the child and its owning controller.
    std::shared_ptr<void> selfGuard_ = std::make_shared<int>(0);
};
