// Turns a gamepad, the keyboard or a scripted sequence into the state of the virtual remote.

#include "virtual_input.h"

#include "controls.h"
#include "prompts.h"
#include "debug_rooms.h"
#include "settings_overlay.h"
#include "input_bindings.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

extern "C" bool PAD_HLE_RumbleEnabled();

namespace Wiimote {
namespace VirtualInputDetail {

constexpr float kDeadZone = 0.2f;
constexpr float kFlick = 0.7f, kFlickRelease = 0.4f;
constexpr uint64_t kPressUs = 200'000;

using namespace Controls;

const std::map<std::string, uint32_t> kNames = {
    {"A", RemoteButton::A}, {"B", RemoteButton::B}, {"1", RemoteButton::One}, {"2", RemoteButton::Two},
    {"PLUS", RemoteButton::Plus}, {"MINUS", RemoteButton::Minus}, {"HOME", RemoteButton::Home},
    {"UP", RemoteButton::Up}, {"DOWN", RemoteButton::Down}, {"LEFT", RemoteButton::Left},
    {"RIGHT", RemoteButton::Right}, {"C", kC}, {"Z", kZ}, {"SUP", kStickUp}, {"SDOWN", kStickDown},
    {"SLEFT", kStickLeft}, {"SRIGHT", kStickRight}, {"SWUP", kSwingUp}, {"SWDOWN", kSwingDown},
    {"SWLEFT", kSwingLeft}, {"SWRIGHT", kSwingRight}, {"THRUST", kThrust}, {"SHAKE", kNunchukShake}, {"SHAKEBOTH", kShakeBoth}, {"GRAB", kGrab},
};

float Axis(SDL_Gamepad* pad, SDL_GamepadAxis axis) {
    return std::clamp(SDL_GetGamepadAxis(pad, axis) / 32767.0f, -1.0f, 1.0f);
}

} // namespace VirtualInputDetail

using namespace VirtualInputDetail;

namespace {
constexpr uint32_t kSetupPage = 0x10000; // above every room number
constexpr uint32_t kBind = 0x18000;
constexpr uint32_t kHostKey = 0x20000;

void PushHostKey(SDL_Scancode code) {
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    for (const bool down : {true, false}) {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID = count > 0 ? SDL_GetWindowID(windows[0]) : 0;
        event.key.scancode = code;
        event.key.key = SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);
        event.key.down = down;
        SDL_PushEvent(&event);
    }
    SDL_free(windows);
}
}

VirtualInputSource::VirtualInputSource() {
    // "12.5:A 14:SRIGHT/2": press A at 12.5 s and hold the stick right for 2 s from 14 s on.
    const char* script = std::getenv("WIICOMPILED_INPUT_SCRIPT");
    std::istringstream entries(script != nullptr ? script : "");
    for (std::string entry; entries >> entry;) {
        const size_t colon = entry.find(':');
        const size_t slash = entry.find('/');
        // "KEY=F10" sends one press of a real keyboard key (SDL's key names, "Page_Down" for blanks).
        if (colon != std::string::npos && entry.compare(colon + 1, 4, "KEY=") == 0) {
            std::string key = entry.substr(colon + 5);
            std::replace(key.begin(), key.end(), '_', ' ');
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            m_script.push_back({at, UINT64_MAX, 0, kHostKey + static_cast<uint32_t>(SDL_GetScancodeFromName(key.c_str()))});
            continue;
        }
        // "PAD=a/0.3", "PAD=-rightx/0.2": a gamepad that exists only in this process, SDL's names.
        if (colon != std::string::npos && entry.compare(colon + 1, 4, "PAD=") == 0) {
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            const auto length = slash == std::string::npos ? kPressUs : static_cast<uint64_t>(std::strtod(entry.c_str() + slash + 1, nullptr) * 1e6);
            m_padScript.push_back({at, at + length, entry.substr(colon + 5, slash == std::string::npos ? slash : slash - colon - 5)});
            continue;
        }
        // "SETUP=2" opens the setup menu on its third page.
        if (colon != std::string::npos && entry.compare(colon + 1, 6, "SETUP=") == 0) {
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            m_script.push_back({at, UINT64_MAX, 0, kSetupPage + static_cast<uint32_t>(std::strtoul(entry.c_str() + colon + 7, nullptr, 10))});
            continue;
        }
        // "BIND=0 ... KEY=J": the keyboard's first action gets the next key, as in the setup menu.
        if (colon != std::string::npos && entry.compare(colon + 1, 5, "BIND=") == 0) {
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            const auto action = std::strtoul(entry.c_str() + colon + 6, nullptr, 10);
            if (action < Controls::kActions.size()) m_script.push_back({at, UINT64_MAX, 0, kBind + static_cast<uint32_t>(action)});
            continue;
        }
        if (colon != std::string::npos && entry.compare(colon + 1, 5, "ROOM=") == 0) {
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            m_script.push_back({at, UINT64_MAX, 0, static_cast<uint32_t>(std::strtoul(entry.c_str() + colon + 6, nullptr, 16))});
            continue;
        }
        if (colon != std::string::npos && entry.compare(colon + 1, std::string::npos, "BOSS") == 0) {
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            m_script.push_back({at, UINT64_MAX, 0, DebugRooms::kGoToBoss});
            continue;
        }
        if (colon != std::string::npos && entry.compare(colon + 1, std::string::npos, "ENDTUTORIAL") == 0) {
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            m_script.push_back({at, UINT64_MAX, 0, DebugRooms::kEndTutorial});
            continue;
        }
        const auto name = colon == std::string::npos ? kNames.end()
                                                     : kNames.find(entry.substr(colon + 1, slash == std::string::npos ? slash : slash - colon - 1));
        if (name == kNames.end()) {
            RT_LOG(RT_TAG_HLE) << "input script: ignored \"" << entry << "\"" << std::endl;
            continue;
        }
        const auto start = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
        const auto length = slash == std::string::npos
            ? kPressUs : static_cast<uint64_t>(std::strtod(entry.c_str() + slash + 1, nullptr) * 1e6);
        m_script.push_back({start, start + length, name->second});
    }
}

// A test program writes the names of the controls to hold down into this file, for example "SUP A".
// "MOVE=1.5/8/-12/3" puts the player there once; the last number only tells two equal requests apart.
static uint32_t LiveControls() {
    static const char* const path = std::getenv("WIICOMPILED_INPUT_LIVE");
    uint32_t controls = 0;
    if (path == nullptr) return controls;
    std::ifstream file(path);
    for (std::string word; file >> word;) {
        if (const auto name = kNames.find(word); name != kNames.end()) controls |= name->second;
        static std::string lastMove;
        float x = 0, y = 0, z = 0;
        if (word != lastMove && std::sscanf(word.c_str(), "MOVE=%f/%f/%f", &x, &y, &z) == 3) {
            lastMove = word;
            DebugRooms::Move(x, y, z);
        }
    }
    return controls;
}

SDL_Gamepad* VirtualInputSource::Pad(uint64_t nowUs) {
    if (m_pad != 0) {
        if (SDL_Gamepad* pad = SDL_GetGamepadFromID(m_pad); pad != nullptr && SDL_GamepadConnected(pad)) return pad;
        m_pad = 0;
    }
    if (nowUs < m_nextPadSearchUs) return nullptr;
    m_nextPadSearchUs = nowUs + 1'000'000;
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    SDL_Gamepad* found = nullptr;
    for (int i = 0; ids != nullptr && i < count && found == nullptr; ++i) {
        if ((found = SDL_GetGamepadFromID(ids[i])) != nullptr) m_pad = ids[i]; // opened by the pad library
    }
    SDL_free(ids);
    if (found != nullptr) {
        const char* name = SDL_GetGamepadName(found);
        RT_LOG(RT_TAG_HLE) << "virtual Wii Remote uses gamepad " << (name != nullptr ? name : "?") << std::endl;
    }
    return found;
}

// The motor runs for the given time only, so renew it while the game keeps it on.
void VirtualInputSource::Rumble(SDL_Gamepad* pad, bool wanted, uint64_t nowUs) {
    if (pad == nullptr || (wanted == m_rumble && !(wanted && nowUs >= m_nextRumbleUs))) return;
    const auto strength = static_cast<Uint16>(wanted ? RuntimeConfigFile::RumbleStrength() * 0xFFFF / 100 : 0);
    SDL_RumbleGamepad(pad, strength, strength, wanted ? 1000 : 0);
    m_nextRumbleUs = nowUs + 500'000;
    m_rumble = wanted;
}

void VirtualInputSource::PlayPadScript(uint64_t sinceStartUs) {
    if (m_padScript.empty()) return;
    if (m_scriptPad == nullptr) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Scripted gamepad";
        desc.Rumble = [](void*, Uint16 low, Uint16 high) -> bool {
            RT_LOGF(RT_TAG_HLE, "scripted gamepad: motors at %d %% and %d %%\n", low * 100 / 0xFFFF, high * 100 / 0xFFFF);
            return true;
        };
        m_scriptPad = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
        if (m_scriptPad == nullptr) {
            RT_LOG(RT_TAG_HLE) << "input script: no virtual gamepad: " << SDL_GetError() << std::endl;
            m_padScript.clear();
            return;
        }
    }
    std::array<int, SDL_GAMEPAD_AXIS_COUNT> axes{};
    axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = -32767; // released
    std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> buttons{};
    for (const PadPress& press : m_padScript) {
        if (sinceStartUs < press.startUs || sinceStartUs >= press.endUs) continue;
        const bool negative = press.input[0] == '-';
        const std::string name = negative ? press.input.substr(1) : press.input;
        if (const auto axis = SDL_GetGamepadAxisFromString(name.c_str()); axis != SDL_GAMEPAD_AXIS_INVALID) axes[axis] = negative ? -32767 : 32767;
        if (const auto button = SDL_GetGamepadButtonFromString(name.c_str()); button != SDL_GAMEPAD_BUTTON_INVALID) buttons[button] = true;
    }
    for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i) SDL_SetJoystickVirtualAxis(m_scriptPad, i, static_cast<Sint16>(axes[i]));
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) SDL_SetJoystickVirtualButton(m_scriptPad, i, buttons[i]);
}

uint32_t VirtualInputSource::PlayScript(uint64_t t) {
    uint32_t controls = 0;
    for (Press& press : m_script) {
        if (press.room >= kHostKey && t >= press.startUs) {
            PushHostKey(static_cast<SDL_Scancode>(std::exchange(press.room, 0) - kHostKey));
        }
        if (press.room >= kBind && press.room < kHostKey && t >= press.startUs) {
            Controls::StartCapture(Controls::Device::Keyboard, std::exchange(press.room, 0) - kBind);
        }
        if (press.room >= kSetupPage && press.room < kBind && t >= press.startUs) {
            settings_overlay::RequestSetupPage(static_cast<int>(std::exchange(press.room, 0) - kSetupPage));
        }
        if (press.room != 0 && press.room < kSetupPage && t >= press.startUs) DebugRooms::Request(std::exchange(press.room, 0));
        if (t >= press.startUs && t < press.endUs) controls |= press.control;
    }
    return controls;
}

void VirtualInputSource::UpdateWhilePaused(uint64_t nowUs) {
    if (m_startUs == 0) return;
    Rumble(Pad(nowUs), false, nowUs);
    PlayPadScript(nowUs - m_startUs);
    PlayScript(nowUs - m_startUs);
    TakeMouseMotion();
    m_gate.Update(0, true);
}

VirtualInput VirtualInputSource::Read(uint64_t nowUs, bool rumble) {
    if (m_startUs == 0) m_startUs = nowUs;
    PlayPadScript(nowUs - m_startUs);
    uint32_t controls = 0;
    VirtualInput input;
    SDL_Gamepad* pad = Pad(nowUs);
    float swingX = 0, swingY = 0;
    const auto [mouseX, mouseY] = TakeMouseMotion();
    std::optional<Vec3> mouseSwing;
    bool usedPad = false, usedKeyboard = false;
    const bool blocked = InputBindings::InputBlocked();
    if (!blocked) {
        const uint32_t fromKeyboard = HeldKeyboard(), fromPad = pad != nullptr ? HeldGamepad(pad) : 0;
        controls |= fromKeyboard | fromPad;
        const MenuKeys menu = HeldMenuKeys(pad);
        usedKeyboard = fromKeyboard != 0 || menu.enter || menu.up || menu.down || menu.left || menu.right;
        usedPad = fromPad != 0 || menu.padSouth || menu.padEast;
        if (!DebugRooms::InFight()) {
            // In menus the arrows select, and the lower and right button of the pad mean OK and back in every layout.
            if (menu.padSouth || menu.padEast) controls &= ~(kZ | kNunchukShake);
            if (menu.up || menu.down || menu.left || menu.right) controls &= ~(kSwingUp | kSwingDown | kSwingLeft | kSwingRight);
            controls |= MenuControls(menu);
        } else {
            mouseSwing = m_mouse.Update(mouseX, mouseY, nowUs, MouseSensitivity());
        }
        if (pad != nullptr) {
            const float x = Axis(pad, SDL_GAMEPAD_AXIS_LEFTX), y = -Axis(pad, SDL_GAMEPAD_AXIS_LEFTY);
            const float length = std::hypot(x, y);
            if (length > kDeadZone) {
                const float scale = (std::min(length, 1.0f) - kDeadZone) / (1.0f - kDeadZone) / length;
                input.stickX = x * scale;
                input.stickY = y * scale;
            }
            swingX = Axis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
            swingY = -Axis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
            usedPad |= length > kFlickRelease || std::hypot(swingX, swingY) > kFlickRelease;
        }
    }
    const bool onBike = DebugRooms::OnBike();
    Prompts::Used(usedPad, usedKeyboard || mouseSwing, pad != nullptr ? SDL_GetGamepadType(pad) : SDL_GAMEPAD_TYPE_UNKNOWN,
                  onBike ? Prompts::Scene::Riding : DebugRooms::InFight() ? Prompts::Scene::OnFoot : Prompts::Scene::Menu);
    controls = m_gate.Update(controls, blocked);
    controls |= PlayScript(nowUs - m_startUs);
    controls |= LiveControls();
    controls = m_grab.Update(controls, nowUs);

    // WIICOMPILED_INPUT_TRACE=1: what the game's remote is told, on every change.
    static const char* const trace = std::getenv("WIICOMPILED_INPUT_TRACE");
    if (trace != nullptr && *trace == '1' && (mouseX != 0 || mouseY != 0)) {
        RT_LOG(RT_TAG_HLE) << "input " << (nowUs - m_startUs) / 1000 << " ms mouse moved " << mouseX << "/" << mouseY << std::endl;
    }
    if (trace != nullptr && *trace == '1' && (controls != m_traced || mouseSwing)) {
        std::string names;
        for (const auto& [name, control] : kNames) if ((controls & control) == control) names += " " + name;
        if (mouseSwing) names += mouseSwing->x > 0 ? " mouse:right" : mouseSwing->x < 0 ? " mouse:left" : mouseSwing->z > 0 ? " mouse:up" : " mouse:down";
        RT_LOG(RT_TAG_HLE) << "input " << (nowUs - m_startUs) / 1000 << " ms" << (DebugRooms::InFight() ? " fight:" : " menu:") << names << std::endl;
        m_traced = controls;
    }

    input.buttons = static_cast<uint16_t>(controls);
    input.c = (controls & kC) != 0;
    input.z = (controls & kZ) != 0;
    const float keyX = ((controls & kStickRight) ? 1.0f : 0.0f) - ((controls & kStickLeft) ? 1.0f : 0.0f);
    const float keyY = ((controls & kStickUp) ? 1.0f : 0.0f) - ((controls & kStickDown) ? 1.0f : 0.0f);
    if (keyX != 0 || keyY != 0) {
        const float length = std::hypot(keyX, keyY);
        input.stickX = keyX / length;
        input.stickY = keyY / length;
    }

    // A flick of the right stick is one swing; it must come back before the next one.
    const float flick = std::hypot(swingX, swingY);
    m_flicked = m_flicked ? flick > kFlickRelease : false;
    Vec3 direction{((controls & kSwingRight) ? 1.0f : 0.0f) - ((controls & kSwingLeft) ? 1.0f : 0.0f),
                   (controls & kThrust) ? 1.0f : 0.0f,
                   ((controls & kSwingUp) ? 1.0f : 0.0f) - ((controls & kSwingDown) ? 1.0f : 0.0f)};
    const bool pressed = direction.x != 0 || direction.y != 0 || direction.z != 0;
    const bool start = (pressed && !m_swingHeld) || (flick > kFlick && !m_flicked);
    if (flick > kFlick && !m_flicked) {
        m_flicked = true;
        direction.x += swingX / flick;
        direction.z += swingY / flick;
    }
    m_swingHeld = pressed;
    if (mouseSwing) direction = *mouseSwing;
    const bool both = (controls & kShakeBoth) != 0; // repeats while held, like the Nunchuk
    if (both) direction = Vec3{0, 0, 1};
    const bool swings = start || mouseSwing || both;
    const RidingSwing riding = swings && onBike ? SwingWhileRiding(direction) : RidingSwing{direction, 0.0f};
    const Vec3 swing = m_swing.Update(swings, riding.remote, nowUs);
    input.remote.x += swing.x;
    input.remote.y += swing.y;
    input.remote.z += swing.z;

    const bool shake = both || (controls & kNunchukShake) != 0;
    // The backflip wants the Nunchuk to go back and forth, a clash up and down: one stroke does both.
    const Vec3 nunchuk = m_shake.Update(m_shakeKey.Update(shake, nowUs), Vec3{0, 1, 1}, nowUs);
    input.nunchuk.x += m_leftHand.Update(riding.nunchukX != 0, Vec3{riding.nunchukX, 0, 0}, nowUs).x;
    input.nunchuk.y += nunchuk.y;
    input.nunchuk.z += nunchuk.z;

    if (trace != nullptr && *trace == '1' && rumble != m_rumbleTraced) {
        RT_LOG(RT_TAG_HLE) << "input " << (nowUs - m_startUs) / 1000 << " ms game switches vibration " << (rumble ? "on" : "off") << std::endl;
        m_rumbleTraced = rumble;
    }
    // A gamepad that lies on the table while someone plays with the mouse stays quiet.
    Rumble(pad, rumble && PAD_HLE_RumbleEnabled() && Prompts::GamepadInUse(), nowUs);
    return input;
}

} // namespace Wiimote
