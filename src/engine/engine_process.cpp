#include "engine_process.h"

#include <deque>
#include <iostream>
#include <memory>
#include <utility>

#ifdef __linux__
#include <sys/prctl.h>
#include <unistd.h>
#elif defined(_WIN32)
#include <windows.h>
#include <cstdlib>
#endif

namespace {
// Time a child gets to exit after END, or after its pipes fail.
constexpr int kExitGraceMs = 2000;
// Time to collect what an exited child left in its pipes. Bounded because a
// descendant can hold them open for as long as it likes.
constexpr int kDrainMs = 500;
} // namespace

std::string describe(const EngineExitInfo &exit)
{
    using enum EngineExitInfo::Forced;
    std::string text =
        exit.forced == StopTimeout ? "Engine did not exit in time and was terminated" :
        exit.forced == TransportFailure ? "Engine was terminated after its connection failed" :
        exit.forced == Teardown ? "Engine was terminated" :
        !exit.waitError.empty() ? "Engine exit status is unavailable" :
        exit.requested ? "Engine exited" :
        exit.termSignal ? "Engine crashed or was killed" : "Engine exited unexpectedly";
    if (exit.exitCode) text += " (exit code " + std::to_string(*exit.exitCode) + ")";
    if (exit.termSignal) text += " (signal " + std::to_string(*exit.termSignal) + ")";
    if (!exit.waitError.empty()) text += ": " + exit.waitError;
    if (!exit.ioError.empty()) text += ": " + exit.ioError;
    return text;
}

EngineProcess::EngineProcess() = default;

EngineProcess::~EngineProcess()
{
    stop();
}

#ifdef __linux__
namespace {
// ENG-03: runs in the forked child, between fork() and exec(), before any
// engine code executes. Async-signal-safe only — prctl/getppid/_exit are;
// std::cerr, logging, and anything allocating are NOT, and must never be
// added here. Sets PR_SET_PDEATHSIG so the kernel SIGKILLs this child the
// moment the GUI process dies for any reason (crash, kill -9, WM-forced
// termination) with no destructor / EOF-on-stdin round trip required. The
// getppid() check is a best-effort race guard for the (rare) case where the
// parent already died between fork() and this callback running — on most
// systems the child gets reparented to PID 1, but under a subreaper the
// reparent target can differ (see docs/instruction/ENG-03-...), so this is
// belt-and-braces on top of PDEATHSIG, not the primary guarantee.
void engineChildSetup(gpointer)
{
    ::prctl(PR_SET_PDEATHSIG, SIGKILL);
    if (::getppid() == 1) ::_exit(1);
}
} // namespace
#elif defined(_WIN32)
namespace {
// PORT-03: Windows has no PR_SET_PDEATHSIG. The equivalent is a Job Object
// with JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE: when the last handle to the job
// closes — which the OS does for us when this (GUI) process exits for any
// reason, including a crash or `taskkill /f` — every process still assigned
// to the job is terminated. One process-wide job is created lazily and each
// spawned engine is assigned to it right after spawn. The job handle is
// deliberately never closed: it must stay open for the whole GUI lifetime,
// and normal process teardown closes it (triggering the kill). This does
// NOT touch the Linux PR_SET_PDEATHSIG path or the plain Gio::Subprocess
// fallback used on other platforms.
HANDLE engineJobObject()
{
    static HANDLE job = [] {
        HANDLE h = ::CreateJobObjectW(nullptr, nullptr);
        if (h) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            ::SetInformationJobObject(h, JobObjectExtendedLimitInformation,
                                     &info, sizeof(info));
        }
        return h;
    }();
    return job;
}

void assignToEngineJob(const Glib::RefPtr<Gio::Subprocess> &proc)
{
    HANDLE job = engineJobObject();
    if (!job || !proc) return;
    // Gio::Subprocess::get_identifier() is the decimal PID string on Windows.
    std::string ident = proc->get_identifier();
    if (ident.empty()) return;
    DWORD pid = static_cast<DWORD>(std::strtoul(ident.c_str(), nullptr, 10));
    if (pid == 0) return;
    HANDLE ph = ::OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, pid);
    if (!ph) return;
    ::AssignProcessToJobObject(job, ph);
    ::CloseHandle(ph);
}
} // namespace
#endif

// One queue per child. Each GTask owns its input until completion, even
// when the main loop has cancelled a read and started the next generation.
struct EngineProcess::Pipes : std::enable_shared_from_this<Pipes> {
    static constexpr size_t maxQueued = 1024 * 1024;
    Glib::RefPtr<Gio::OutputStream> input;
    Glib::RefPtr<Gio::InputStream> output, diagnostic;
    Glib::RefPtr<Gio::Cancellable> readCancel = Gio::Cancellable::create();
    Glib::RefPtr<Gio::Cancellable> writeCancel = Gio::Cancellable::create();
    std::string partial[2];
    std::deque<std::string> queue;
    size_t bytes = 0;
    bool draining = false; // END is on its way: read output only to discard it
    std::function<void(const std::string &)> failed;

    struct Write {
        std::shared_ptr<Pipes> owner;
        std::string data;
    };

    static void writeBlock(GTask *task, gpointer stream, gpointer data, GCancellable *cancel)
    {
        // Pollable GIO pipes can issue a large blocking write inline even
        // from write_all_async() when only part of a block fits. Only this
        // worker may wait for pipe capacity. It owns no controller or GTK data.
        const auto &block = static_cast<Write *>(data)->data;
        GError *error = nullptr;
        if (g_output_stream_write_all(G_OUTPUT_STREAM(stream), block.data(), block.size(),
                                      nullptr, cancel, &error))
            g_task_return_boolean(task, true);
        else
            g_task_return_error(task, error);
    }

    static void written(GObject *, GAsyncResult *result, gpointer)
    {
        auto *task = G_TASK(result);
        auto *write = static_cast<Write *>(g_task_get_task_data(task));
        auto &self = *write->owner;
        GError *error = nullptr;
        if (!g_task_propagate_boolean(task, &error)) {
            // Cancelling is our own doing and says nothing about the child.
            if (!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
                self.failed(error->message);
            g_error_free(error);
            return;
        }
        self.bytes -= write->data.size();
        self.queue.pop_front();
        if (!self.queue.empty() && !self.writeCancel->is_cancelled()) self.writeNext();
    }

    void writeNext()
    {
        auto *task = g_task_new(input->gobj(), writeCancel->gobj(), written, nullptr);
        g_task_set_task_data(task, new Write{shared_from_this(), std::move(queue.front())},
                             [](gpointer data) { delete static_cast<Write *>(data); });
        g_task_run_in_thread(task, writeBlock);
        g_object_unref(task);
    }

    // Nobody wants these bytes, but a child with a full pipe never reaches its
    // exit. No line assembly, and a priority below GTK redraw so that a flood
    // cannot freeze the window. Cancelling readCancel ends the chain.
    static void drain(const std::shared_ptr<Pipes> &pipes, const Glib::RefPtr<Gio::InputStream> &stream)
    {
        stream->read_bytes_async(8192,
            [pipes, stream](const Glib::RefPtr<Gio::AsyncResult> &result) {
                discard(pipes, stream, result);
            }, pipes->readCancel, Glib::PRIORITY_DEFAULT_IDLE);
    }

    static void discard(const std::shared_ptr<Pipes> &pipes, const Glib::RefPtr<Gio::InputStream> &stream,
                        const Glib::RefPtr<Gio::AsyncResult> &result)
    {
        try {
            if (stream->read_bytes_finish(result)->get_size()) drain(pipes, stream);
        } catch (const Glib::Error &) {
            // cancelled or broken, and nothing is left to report it to
        }
    }
};

// Everything that belongs to one spawned process. Pending callbacks share it,
// so it outlives its retirement and, if need be, the EngineProcess.
struct EngineProcess::Child {
    Glib::RefPtr<Gio::Subprocess> proc;
    std::shared_ptr<Pipes> pipes = std::make_shared<Pipes>();
    Glib::RefPtr<Gio::Cancellable> waitCancel = Gio::Cancellable::create(); // tests only
    sigc::connection timer; // exit grace before the wait completes, drain bound after
    EngineExitInfo info;
    std::vector<std::function<void()>> completions;
    bool closed = false;   // no more input
    bool waited = false;   // the OS wait is over
    bool finished = false; // reported
    bool drainExpired = false;
    bool eof[2] = {};
};

bool EngineProcess::accepting() const { return child_ && !child_->closed; }

std::string EngineProcess::pid() const
{
    return child_ ? std::string(child_->proc->get_identifier()) : std::string();
}

void EngineProcess::cancelWait()
{
    if (const auto &child = child_ ? child_ : stopping_) child->waitCancel->cancel();
}

bool EngineProcess::start(const std::string &enginePath,
                          const std::vector<std::string> &arguments,
                          const std::string &workingDirectory)
{
    stop();
    lastExit_.reset();
    try {
        auto launcher = Gio::SubprocessLauncher::create(
            Gio::Subprocess::Flags::STDIN_PIPE | Gio::Subprocess::Flags::STDOUT_PIPE |
            Gio::Subprocess::Flags::STDERR_PIPE);
        if (!workingDirectory.empty()) launcher->set_cwd(workingDirectory);
#ifdef __linux__
        g_subprocess_launcher_set_child_setup(
            launcher->gobj(), &engineChildSetup, nullptr, nullptr);
#endif
        std::vector<std::string> argv{enginePath};
        argv.insert(argv.end(), arguments.begin(), arguments.end());
        auto child = std::make_shared<Child>();
        child->proc = launcher->spawn(argv);
#ifdef _WIN32
        assignToEngineJob(child->proc);
#endif
        child_ = child;
        auto &pipes = *child->pipes;
        pipes.input = child->proc->get_stdin_pipe();
        pipes.output = child->proc->get_stdout_pipe();
        pipes.diagnostic = child->proc->get_stderr_pipe();
        std::weak_ptr<void> guard = selfGuard_;
        pipes.failed = [this, guard, weak = std::weak_ptr(child)](const auto &error) {
            const auto child = weak.lock();
            if (child && !guard.expired()) fail(child, error);
        };
        wait(child);
        read(child, false);
        read(child, true);
        return true;
    } catch (const Glib::Error &e) {
        stop();
        signal_error_received.emit(e.what());
        return false;
    }
}

void EngineProcess::force(Child &child, EngineExitInfo::Forced reason)
{
    if (child.waited) return; // it ended on its own
    if (child.info.forced == EngineExitInfo::Forced::None) child.info.forced = reason;
    child.pipes->writeCancel->cancel();
    child.proc->force_exit(); // safe if the child has just exited
}

void EngineProcess::stop()
{
    for (auto *slot : {&child_, &stopping_}) {
        const auto child = std::exchange(*slot, nullptr);
        if (!child) continue;
        child->closed = true;
        child->info.requested = true;
        child->pipes->draining = true;
        child->pipes->readCancel->cancel();
        child->pipes->writeCancel->cancel();
        // The pending wait, or the drain bound after it, still reports this
        // child and runs any completions.
        if (!child->waited) {
            child->timer.disconnect();
            force(*child, EngineExitInfo::Forced::Teardown);
        }
    }
}

void EngineProcess::stopAsync(std::function<void()> onComplete)
{
    const auto child = child_ ? child_ : stopping_;
    if (!child) {
        if (onComplete) onComplete();
        return;
    }
    if (onComplete) child->completions.push_back(std::move(onComplete));
    if (child != child_) return; // join the stop already under way

    stopping_ = std::exchange(child_, nullptr);
    child->closed = true;
    child->info.requested = true;
    // END may still be queued. Keep the writer alive through orderly exit, and
    // the readers too: the reads already pending carry on as a drain.
    child->pipes->draining = true;
    if (child->waited) return; // the drain bound finishes it
    child->timer.disconnect();
    child->timer = Glib::signal_timeout().connect(
        [child] {
            force(*child, EngineExitInfo::Forced::StopTimeout);
            return false;
        }, kExitGraceMs);
}

// Registered at spawn and never repeated: this is the only proof of an exit.
void EngineProcess::wait(const std::shared_ptr<Child> &child)
{
    std::weak_ptr<void> guard = selfGuard_;
    child->proc->wait_async(
        [this, child, guard](const Glib::RefPtr<Gio::AsyncResult> &result) {
            auto &info = child->info;
            try {
                child->proc->wait_finish(result);
                if (child->proc->get_if_exited()) info.exitCode = child->proc->get_exit_status();
                else if (child->proc->get_if_signaled()) info.termSignal = child->proc->get_term_sig();
            } catch (const Glib::Error &e) {
                info.waitError = e.what();
                child->proc->force_exit();
            }
#ifndef _WIN32
            // A forced child cannot report an exit code, so it left first.
            // Windows reports termination as an exit code and cannot tell.
            if (info.exitCode) info.forced = EngineExitInfo::Forced::None;
#endif
            child->waited = child->closed = true;
            child->timer.disconnect();
            child->pipes->writeCancel->cancel();
            if (guard.expired()) return;
            if (!child->pipes->draining && !(child->eof[0] && child->eof[1])) {
                child->timer = Glib::signal_timeout().connect(
                    [this, child, guard] {
                        child->drainExpired = true;
                        if (!guard.expired()) finishIfDone(child);
                        return false;
                    }, kDrainMs);
            }
            finishIfDone(child);
        }, child->waitCancel);
}

void EngineProcess::finishIfDone(const std::shared_ptr<Child> &child)
{
    if (child->finished || !child->waited) return;
    if (!child->pipes->draining && !(child->eof[0] && child->eof[1]) && !child->drainExpired)
        return;
    child->finished = true;
    child->timer.disconnect();
    std::weak_ptr<void> guard = selfGuard_;

    // The drain bound can cut a stream off before its last newline arrived.
    for (bool diagnostic : {false, true}) {
        auto line = std::exchange(child->pipes->partial[diagnostic], {});
        if (line.ends_with('\r')) line.pop_back();
        if (child->pipes->draining || line.empty()) continue;
        if (diagnostic) signal_error_received.emit(line);
        else signal_line_received.emit(line);
        if (guard.expired()) return;
    }
    // Before retiring: an observer of this line may stop or reload, which has
    // to find this child so that no death signal follows for it.
    if (!child->pipes->draining && !child->info.ioError.empty()) {
        signal_error_received.emit(child->info.ioError);
        if (guard.expired()) return;
    }
    // A descendant can still hold an output handle, so do not wait for EOF.
    child->pipes->readCancel->cancel();

    // Retire before any callback that might start the next child.
    if (child_ == child) child_.reset();
    if (stopping_ == child) stopping_.reset();
    const auto completions = std::move(child->completions);
    lastExit_ = child->info;

    if (!child->info.requested) signal_process_died.emit();
    for (const auto &completion : completions) {
        if (guard.expired()) return;
        completion();
    }
}

bool EngineProcess::writeLines(std::span<const std::string_view> lines)
{
    if (!accepting()) return false;
    auto pipes = child_->pipes;
    std::string block;
    for (auto line : lines) {
        if (line.find_first_of("\n\r\0", 0, 3) != std::string_view::npos ||
            line.size() >= Pipes::maxQueued - pipes->bytes - block.size()) return false;
        block.append(line).push_back('\n');
    }
    if (block.empty()) return true;

    pipes->bytes += block.size();
    pipes->queue.push_back(std::move(block));
    if (pipes->queue.size() == 1) pipes->writeNext();
    for (auto line : lines) signal_line_sent.emit(std::string(line));
    return true;
}

// The pipes can no longer be relied on. The child may still be cleaning up, so
// it gets the same grace as after END before the GUI terminates it.
void EngineProcess::fail(const std::shared_ptr<Child> &child, const std::string &message)
{
    auto &info = child->info;
    if (child->finished || info.requested || info.forced != EngineExitInfo::Forced::None) return;
    if (info.ioError.empty()) info.ioError = message;
    if (child->closed) return; // already leaving
    child->closed = true;
    child->timer = Glib::signal_timeout().connect(
        [child] {
            force(*child, EngineExitInfo::Forced::TransportFailure);
            return false;
        }, kExitGraceMs);
}

void EngineProcess::read(const std::shared_ptr<Child> &child, bool diagnostic)
{
    const auto pipes = child->pipes;
    const auto stream = diagnostic ? pipes->diagnostic : pipes->output;
    std::weak_ptr<void> guard = selfGuard_;
    stream->read_bytes_async(8192,
        [this, child, pipes, stream, diagnostic, guard](const Glib::RefPtr<Gio::AsyncResult> &result) {
            if (pipes->draining) return Pipes::discard(pipes, stream, result);
            if (guard.expired() || child->finished) return;
            auto &line = pipes->partial[diagnostic];
            auto emit = [&] {
                if (line.ends_with('\r')) line.pop_back();
                if (line.empty()) return true; // padding, not a reply
                if (diagnostic) signal_error_received.emit(line);
                else signal_line_received.emit(line);
                line.clear();
                // An observer asked for shutdown. No read is pending here.
                if (pipes->draining) {
                    Pipes::drain(pipes, stream);
                    return false;
                }
                return !guard.expired();
            };
            auto closed = [&] {
                child->eof[diagnostic] = true;
                finishIfDone(child);
            };
            Glib::RefPtr<Glib::Bytes> bytes;
            try {
                bytes = stream->read_bytes_finish(result);
            } catch (const Glib::Error &e) {
                if (!diagnostic) fail(child, e.what());
                else signal_error_received.emit(e.what());
                if (!guard.expired()) closed();
                return;
            }
            gsize count = 0;
            auto data = static_cast<const char *>(bytes->get_data(count));
            if (!count) {
                if (!line.empty() && !emit()) return;
                // A child is allowed to close stderr and keep answering.
                if (!diagnostic) fail(child, {});
                return closed();
            }
            for (std::string_view chunk(data, count); !chunk.empty();) {
                const auto newline = chunk.find('\n');
                line.append(chunk.substr(0, newline));
                if (line.size() > Pipes::maxQueued) {
                    // Not a child to wait for. Discard the rest of this stream.
                    line.clear();
                    fail(child, "Engine output line exceeds 1 MiB");
                    force(*child, EngineExitInfo::Forced::TransportFailure);
                    Pipes::drain(pipes, stream);
                    return closed();
                }
                if (newline == std::string_view::npos) break;
                if (!emit()) return;
                chunk.remove_prefix(newline + 1);
            }
            read(child, diagnostic);
        }, pipes->readCancel);
}
