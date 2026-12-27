#pragma once

// What the player can do, the default bindings and the timing rules. No SDL in here, so tests can drive it.

#include "virtual_remote.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>

namespace Controls {

namespace RemoteButton = Wiimote::RemoteButton;

// Controls beyond the remote's own buttons (RemoteButton in the low 16 bits).
enum : uint32_t {
    kC = 1u << 16, kZ = 1u << 17, kStickUp = 1u << 18, kStickDown = 1u << 19, kStickLeft = 1u << 20,
    kStickRight = 1u << 21, kSwingUp = 1u << 22, kSwingDown = 1u << 23, kSwingLeft = 1u << 24,
    kSwingRight = 1u << 25, kThrust = 1u << 26, kNunchukShake = 1u << 27,
    kShakeBoth = 1u << 29, // both hands, for as long as it is held
    kGrab = 1u << 28, // the A button, held long enough for the game to grab instead of punching
};

struct Action {
    const char* key;      // in Config.toml, behind "pad_" or "key_"
    const char* label;
    uint32_t control;
    const char* shown;    // gamepad, layout "shown": the pad's A is the A on the screen
    const char* modern;   // gamepad, layout "modern"
    const char* keyboard; // keyboard and mouse; several inputs are separated by " | "
};

// Names follow the game's own page OPTIONS, CONTROLS.
inline constexpr std::array<Action, 23> kActions = {{
    {"attack", "Attack / OK", RemoteButton::A, "a", "x", "Mouse Left | Return"},
    {"chainsaw", "Chainsaw (hold) / Back", RemoteButton::B, "righttrigger | b", "righttrigger", "Mouse Right"},
    {"grab", "Grab", kGrab, "y", "y", "E"},
    {"jump", "Jump", kZ, "x", "a", "Space"},
    {"backflip", "Backflip", kNunchukShake, "leftshoulder", "b", "Left Ctrl"},
    {"lock_on", "Lock on (hold) / reset camera", kC, "lefttrigger", "lefttrigger", "Left Shift"},
    {"uppercut", "Swing up", kSwingUp, "", "", "Up"},
    {"swing_down", "Swing down", kSwingDown, "", "", "Down"},
    {"backfist_left", "Swing left", kSwingLeft, "", "", "Left"},
    {"backfist_right", "Swing right", kSwingRight, "", "", "Right"},
    {"thrust", "Thrust forward", kThrust, "rightshoulder", "rightshoulder", "V"},
    {"pick_up", "Pick up", RemoteButton::Up, "dpup", "dpup", "F"},
    {"taunt", "Taunt", RemoteButton::Down, "dpdown", "dpdown", "T"},
    {"weapon_left", "Previous weapon", RemoteButton::Left, "dpleft", "dpleft", "Q"},
    {"weapon_right", "Next weapon", RemoteButton::Right, "dpright", "dpright", "R"},
    {"pause", "Pause / map", RemoteButton::Minus, "start", "start", "Escape"},
    {"plus", "Plus button", RemoteButton::Plus, "back", "back", "Backspace"},
    {"home", "Home button", RemoteButton::Home, "guide", "guide", "Home"},
    {"move_up", "Move forward", kStickUp, "", "", "W"},
    {"move_down", "Move back", kStickDown, "", "", "S"},
    {"move_left", "Move left", kStickLeft, "", "", "A"},
    {"move_right", "Move right", kStickRight, "", "", "D"},
    {"shake", "Shake both hands (hold)", kShakeBoth, "leftstick", "leftstick", "C"},
}};

// The inputs that always mean the same in the game's menus, whatever they are bound to in a fight.
struct MenuKeys {
    bool padSouth = false, padEast = false, enter = false, up = false, down = false, left = false, right = false;
};

inline uint32_t MenuControls(const MenuKeys& keys) {
    return (keys.padSouth || keys.enter ? RemoteButton::A : 0u) | (keys.padEast ? RemoteButton::B : 0u) |
           (keys.up ? RemoteButton::Up : 0u) | (keys.down ? RemoteButton::Down : 0u) |
           (keys.left ? RemoteButton::Left : 0u) | (keys.right ? RemoteButton::Right : 0u);
}

// The game grabs once A has been down for more than 8 steps of 1/30 s, so a tap has to last that long.
class GrabHold {
public:
    static constexpr uint64_t kHoldUs = 400'000;
    uint32_t Update(uint32_t controls, uint64_t nowUs) {
        const bool pressed = (controls & kGrab) != 0;
        if (pressed && !m_pressed) m_untilUs = nowUs + kHoldUs;
        m_pressed = pressed;
        controls &= ~kGrab;
        return pressed || nowUs < m_untilUs ? controls | RemoteButton::A : controls;
    }

private:
    bool m_pressed = false;
    uint64_t m_untilUs = 0;
};

// Whatever is still held when a menu closes belongs to the menu, not to the game.
class ReleaseGate {
public:
    uint32_t Update(uint32_t controls, bool blocked) {
        if (blocked) {
            m_ignored = ~0u;
            return 0;
        }
        m_ignored &= controls;
        return controls & ~m_ignored;
    }

private:
    uint32_t m_ignored = 0;
};

// Quick mouse movements become swings, one for each movement and direction.
class MouseSwing {
public:
    static constexpr uint64_t kWindowUs = 80'000;
    static constexpr float kDistance = 140.0f; // counts within the window, at sensitivity 1

    std::optional<Wiimote::Vec3> Update(float dx, float dy, uint64_t nowUs, float sensitivity) {
        if (dx != 0 || dy != 0) m_moves.push_back({dx, dy, nowUs});
        while (!m_moves.empty() && nowUs - m_moves.front().atUs > kWindowUs) m_moves.pop_front();
        float x = 0, y = 0;
        for (const Move& m : m_moves) { x += m.x; y += m.y; }
        const float needed = kDistance / std::max(sensitivity, 0.05f), length = std::hypot(x, y);
        if (length < needed * 0.35f && nowUs - m_lastUs > kWindowUs) m_ready = true;
        const bool back = x * m_lastX + y * m_lastY < 0;
        if (length < needed || !(m_ready || back)) return std::nullopt;
        m_ready = false;
        m_lastX = x; m_lastY = y; m_lastUs = nowUs;
        m_moves.clear();
        // The game knows sideways and up/down only.
        if (std::fabs(x) > std::fabs(y)) return Wiimote::Vec3{x > 0 ? 1.0f : -1.0f, 0, 0};
        return Wiimote::Vec3{0, 0, y < 0 ? 1.0f : -1.0f};
    }

private:
    struct Move { float x, y; uint64_t atUs; };
    std::deque<Move> m_moves;
    float m_lastX = 0, m_lastY = 0;
    uint64_t m_lastUs = 0;
    bool m_ready = true;
};

} // namespace Controls
