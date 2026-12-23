#pragma once

#include "engine_process.h"
#include <gomo/transport/transport.hpp>
#include <mutex>
#include <utility>

// Private to the C++23 adapter. EngineProcess delivers owned lines to the GLib
// context. Stage a whole command/search while libgomo holds its write mutex,
// then enqueue it atomically and emit outbound logs *after* release. A GUI
// callback can never reenter the adapter halfway through a BOARD block.
class GioTransport final : public gomo::Transport {
    using Result = std::expected<void, gomo::TransportError>;
    using Error = gomo::TransportError;
    std::mutex mutex_;
    gomo::TransportListener *listener_ = nullptr;
    bool closed_ = false;
    std::vector<std::string> lines_;
    size_t bytes_ = 0;

public:
    Result start(gomo::TransportListener &listener) override
    {
        std::lock_guard lock(mutex_);
        if (closed_) return std::unexpected(Error::Closed);
        if (listener_) return std::unexpected(Error::AlreadyStarted);
        listener_ = &listener;
        return {};
    }

    Result writeLine(std::string_view line) override { return writeLines({&line, 1}); }

    Result writeLines(std::span<const std::string_view> lines) override
    {
        std::lock_guard lock(mutex_);
        if (closed_) return std::unexpected(Error::Closed);
        if (!listener_) return std::unexpected(Error::NotStarted);
        auto total = bytes_;
        for (auto line : lines) {
            if (line.empty() || line.find_first_of("\r\n\0", 0, 3) != line.npos ||
                line.size() >= 1024 * 1024 - total) return std::unexpected(Error::InvalidLine);
            total += line.size() + 1;
        }
        bytes_ = total;
        for (auto line : lines) lines_.emplace_back(line);
        return {};
    }

    // The sole reader and owner call feed/flush/close on the main context.
    void feed(std::string_view line)
    {
        if (listener_) listener_->onLine(line);
    }

    bool flush(EngineProcess &process, bool commit)
    {
        std::vector<std::string> lines;
        {
            std::lock_guard lock(mutex_);
            lines.swap(lines_);
            bytes_ = 0;
        }
        if (!commit) return false;
        std::vector<std::string_view> views(lines.begin(), lines.end());
        return process.writeLines(views);
    }

    void close() override
    {
        gomo::TransportListener *listener;
        {
            std::lock_guard lock(mutex_);
            closed_ = true;
            listener = std::exchange(listener_, nullptr);
        }
        if (listener) listener->onClosed(gomo::CloseReason::Requested);
    }
};
