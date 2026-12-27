#pragma once

// The clock behind everything the game measures. It stands still while the setup menu pauses the game.

#include <atomic>
#include <chrono>

struct GameClock {
    using Host = std::chrono::steady_clock;
    using rep = Host::rep;
    using period = Host::period;
    using duration = Host::duration;
    using time_point = Host::time_point;
    static constexpr bool is_steady = true;

    static time_point now() noexcept {
        const rep pausedAt = s_pausedAt.load(std::memory_order_acquire);
        const time_point host = pausedAt != 0 ? time_point(duration(pausedAt)) : Host::now();
        return host - duration(s_pausedFor.load(std::memory_order_acquire));
    }
    static void Pause() noexcept { s_pausedAt.store(Host::now().time_since_epoch().count(), std::memory_order_release); }
    // Returns how long the pause was.
    static duration Resume() noexcept {
        const rep pausedAt = s_pausedAt.load(std::memory_order_acquire);
        if (pausedAt == 0) return duration::zero();
        const rep length = Host::now().time_since_epoch().count() - pausedAt;
        // In between a reader may see the time step back by the length of the pause, never forward.
        s_pausedFor.fetch_add(length, std::memory_order_acq_rel);
        s_pausedAt.store(0, std::memory_order_release);
        return duration(length);
    }

private:
    static inline std::atomic<rep> s_pausedAt{0};
    static inline std::atomic<rep> s_pausedFor{0};
};
