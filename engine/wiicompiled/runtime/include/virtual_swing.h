#pragma once

#include "virtual_remote.h"

#include <cmath>
#include <cstdint>

namespace Wiimote {

// Turns presses into strokes of the remote. A stroke takes a moment, so a press during one is kept
// and follows right after it. Otherwise quick shaking, as the chainsaw duels want it, loses presses.
class SwingQueue {
public:
    static constexpr uint64_t kStrokeUs = 260'000;
    static constexpr float kStrokeG = 4.0f;
    // Strokes that follow without a pause are shaking, which drives a real sensor to its limit. MadWorld wants
    // | |acceleration| - 1 | of both hands to exceed 3.25 on average in a clash, but cuts
    // each axis (remote about 3.4 g, nunchuk 2.1 g). A hand shakes in an arc, so shaking moves along y as well.
    static constexpr float kShakeG = 8.0f;

    // Speeding up, then braking.
    static float Stroke(uint64_t elapsedUs) {
        return elapsedUs >= kStrokeUs ? 0.0f
            : kStrokeG * std::sin(2.0f * 3.14159265f * static_cast<float>(elapsedUs) / static_cast<float>(kStrokeUs));
    }

    // Returns the acceleration of the running stroke at this moment.
    Vec3 Update(bool pressed, Vec3 direction, uint64_t nowUs) {
        const bool running = m_startUs != 0 && nowUs - m_startUs < kStrokeUs;
        if (pressed && running) {
            m_next = direction; // only the latest one, so strokes stop when the presses stop
            m_waiting = true;
        } else if (!running && (pressed || m_waiting)) {
            m_direction = pressed ? direction : m_next;
            m_startUs = nowUs;
            m_shaking = m_waiting;
            m_waiting = false;
        }
        const float g = m_startUs != 0 ? (m_shaking ? kShakeG / kStrokeG : 1.0f) * Stroke(nowUs - m_startUs) : 0.0f;
        return {m_direction.x * g, m_shaking ? g : m_direction.y * g, m_direction.z * g};
    }

private:
    uint64_t m_startUs = 0;
    bool m_shaking = false;
    Vec3 m_direction{}, m_next{};
    bool m_waiting = false;
};

// A short press is one stroke; a held one goes on shaking. The queue keeps every press that comes during a stroke,
// so the held button may only ask again when the stroke is nearly over.
class HeldShake {
public:
    bool Update(bool held, uint64_t nowUs) {
        if (held && !m_held) m_sinceUs = nowUs;
        const bool first = held && !m_held;
        m_held = held;
        return first || (held && nowUs - m_sinceUs >= SwingQueue::kStrokeUs * 3 / 4);
    }

private:
    bool m_held = false;
    uint64_t m_sinceUs = 0;
};

struct RidingSwing {
    Vec3 remote;
    float nunchukX;
};

// On the motorbike each hand has its side: a sideways jerk of the remote throws the bike to the right, one of the
// Nunchuk to the left (801A69EC and 801A6A20: x above 1.3, the remote is asked first). The remote's half that counts
// comes first to the right; to the left it comes last, when the Nunchuk's jerk has already been taken.
inline RidingSwing SwingWhileRiding(Vec3 direction) {
    if (direction.x == 0 || std::fabs(direction.x) < std::fabs(direction.z)) return {direction, 0.0f};
    const bool left = direction.x < 0;
    return {Vec3{left ? 1.0f : -1.0f, direction.y, 0.0f}, left ? -1.0f : 0.0f};
}

} // namespace Wiimote
