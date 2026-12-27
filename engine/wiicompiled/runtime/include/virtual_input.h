#pragma once

// Gamepad, keyboard or scripted input for the virtual Wii Remote (virtual_remote.h).

#include "control_logic.h"
#include "virtual_remote.h"
#include "virtual_swing.h"

#include <cstdint>
#include <string>
#include <vector>

struct SDL_Gamepad;
struct SDL_Joystick;

namespace Wiimote {

class VirtualInputSource {
public:
    VirtualInputSource();
    VirtualInput Read(uint64_t nowUs, bool rumble);
    void UpdateWhilePaused(uint64_t nowUs);

private:
    struct Press {
        uint64_t startUs, endUs;
        uint32_t control;
        uint32_t room = 0; // "42:ROOM=302" jumps there once, "50:ENDTUTORIAL" ends the tutorial, "50:BOSS" goes to the boss (debug_rooms.h)
    };
    SDL_Gamepad* Pad(uint64_t nowUs);

    struct PadPress {
        uint64_t startUs, endUs;
        std::string input;
    };
    void PlayPadScript(uint64_t sinceStartUs);
    uint32_t PlayScript(uint64_t sinceStartUs);

    std::vector<Press> m_script;
    std::vector<PadPress> m_padScript;
    void Rumble(SDL_Gamepad* pad, bool wanted, uint64_t nowUs);

    SDL_Joystick* m_scriptPad = nullptr;
    uint64_t m_startUs = 0, m_nextPadSearchUs = 0, m_nextRumbleUs = 0;
    uint32_t m_pad = 0;
    SwingQueue m_swing, m_shake, m_leftHand;
    HeldShake m_shakeKey;
    Controls::GrabHold m_grab;
    Controls::ReleaseGate m_gate;
    Controls::MouseSwing m_mouse;
    uint32_t m_traced = 0;
    bool m_swingHeld = false, m_flicked = false, m_rumble = false, m_rumbleTraced = false;
};

} // namespace Wiimote
