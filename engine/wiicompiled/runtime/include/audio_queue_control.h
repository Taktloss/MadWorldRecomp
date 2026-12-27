#pragma once

#include <algorithm>
#include <cstdint>

// Keeps a small reserve between the game's 3 ms sound blocks and the output device. Blocks arrive
// at the pace of the game's frames, the device takes about 20 ms at once: without a reserve every
// late block is an audible gap. No SDL in here, so tests can drive it.
class AudioQueueControl {
public:
    static constexpr double kTargetMs = 60.0;
    static constexpr double kLimitMs = 200.0;
    // The game catches up on its own after a stall up to this long (kMaxCatchUp in audio.cpp).
    static constexpr double kCatchUpMs = 100.0;
    // Largest speed change used to steer the reserve: 0.5 % is about 9 cents of pitch.
    static constexpr double kMaxSteer = 0.005;

    struct Step {
        double silenceMs = 0.0; // to queue before the block
        bool drop = false;      // queue is full: leave the block out
        double speed = 1.0;     // playback speed, above 1 drains the queue
    };

    Step OnBlock(double nowMs, double queuedMs, double blockMs) {
        Step step;
        const bool stalled = m_last < 0.0 || nowMs - m_last > kCatchUpMs;
        m_last = nowMs;
        if (queuedMs <= 0.0 && stalled) {
            step.silenceMs = kTargetMs;
            m_average = kTargetMs;
        } else {
            // Averaged over about 300 blocks (1 s): the level jumps by a whole device period.
            m_average += (queuedMs - m_average) / 300.0;
        }
        step.drop = queuedMs + step.silenceMs + blockMs > kLimitMs;
        step.speed = 1.0 + std::clamp((m_average - kTargetMs) / kTargetMs, -1.0, 1.0) * kMaxSteer;
        return step;
    }

private:
    double m_last = -1.0;
    double m_average = kTargetMs;
};
