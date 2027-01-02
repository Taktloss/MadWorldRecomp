#include "menu_text.h"
#include "controls.h"

#include "runtime_config.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string_view>
#include <vector>

namespace Controls {
namespace {
constexpr float kAxisPressed = 0.3f;
constexpr int kAxisCaptured = 20000;
constexpr const char* kMouseNames[] = {"", "Mouse Left", "Mouse Middle", "Mouse Right", "Mouse 4", "Mouse 5"};

struct Input {
    enum Kind { Button, Axis, Key, Mouse, Wheel } kind;
    int code;
    int sign = 1;
};
using Bindings = std::array<std::vector<Input>, kActions.size()>;

std::mutex g_mutex;
Bindings g_pad, g_keys;
bool g_loaded = false, g_modern = false, g_mouse = true;
float g_sensitivity = 1.0f;
std::atomic<int> g_padType{SDL_GAMEPAD_TYPE_UNKNOWN};
std::atomic<uint32_t> g_changes{0};
std::atomic<int> g_wheel{0}; // one wheel notch for the next HeldKeyboard, -1 up, +1 down
std::atomic<bool> g_captured{false}, g_capturing{false};
Device g_captureDevice{};
size_t g_captureAction = 0;
std::mutex g_motionMutex;
float g_motionX = 0, g_motionY = 0;
uint64_t g_motionFrom = 0; // SDL event thread only

std::optional<Input> Parse(Device device, const std::string& name) {
    for (int i = 1; i <= 5; ++i) if (name == kMouseNames[i]) return Input{Input::Mouse, i};
    if (name == "Wheel Up") return Input{Input::Wheel, -1};
    if (name == "Wheel Down") return Input{Input::Wheel, 1};
    const auto key = [&]() -> std::optional<Input> {
        const SDL_Scancode code = SDL_GetScancodeFromName(name.c_str());
        return code != SDL_SCANCODE_UNKNOWN ? std::optional(Input{Input::Key, code}) : std::nullopt;
    };
    const auto pad = [&]() -> std::optional<Input> {
        const bool negative = !name.empty() && name[0] == '-';
        const std::string plain = negative || (!name.empty() && name[0] == '+') ? name.substr(1) : name;
        if (const auto axis = SDL_GetGamepadAxisFromString(plain.c_str()); axis != SDL_GAMEPAD_AXIS_INVALID) return Input{Input::Axis, axis, negative ? -1 : 1};
        if (const auto button = SDL_GetGamepadButtonFromString(plain.c_str()); button != SDL_GAMEPAD_BUTTON_INVALID) return Input{Input::Button, button};
        return std::nullopt;
    };
    // The launcher's bindings may put a key in a pad list or a pad button in a key list.
    // The list's own device wins where a name means both (A is the key A, a is the pad's A).
    if (device == Device::Keyboard) {
        if (const auto input = key()) return input;
        return pad();
    }
    if (const auto input = pad()) return input;
    return key();
}

std::string Name(const Input& input) {
    switch (input.kind) {
    case Input::Mouse: return kMouseNames[input.code];
    case Input::Key: return SDL_GetScancodeName(static_cast<SDL_Scancode>(input.code));
    case Input::Button: return SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(input.code));
    case Input::Wheel: return input.code < 0 ? "Wheel Up" : "Wheel Down";
    case Input::Axis: break;
    }
    const auto axis = static_cast<SDL_GamepadAxis>(input.code);
    const bool trigger = axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    return std::string(trigger ? "" : input.sign < 0 ? "-" : "+") + SDL_GetGamepadStringForAxis(axis);
}

// Names on an Xbox pad; Config.toml keeps SDL's names.
std::string Label(const Input& input) {
    static constexpr std::pair<std::string_view, const char*> kLabels[] = {
        {"a", "A"}, {"b", "B"}, {"x", "X"}, {"y", "Y"}, {"lefttrigger", "LT"}, {"righttrigger", "RT"}, {"leftshoulder", "LB"}, {"rightshoulder", "RB"},
        {"dpup", "D-pad up"}, {"dpdown", "D-pad down"}, {"dpleft", "D-pad left"}, {"dpright", "D-pad right"}, {"start", "Start"}, {"back", "Back"},
        {"guide", "Guide"}, {"leftstick", "Left stick click"}, {"rightstick", "Right stick click"}, {"+rightx", "Right stick right"},
        {"-rightx", "Right stick left"}, {"+righty", "Right stick down"}, {"-righty", "Right stick up"},
    };
    const std::string name = Name(input);
    if (input.kind == Input::Button || input.kind == Input::Axis) {
        for (const auto& [key, label] : kLabels) if (name == key) return Tr(label);
    }
    return Tr(name.c_str());
}

// What is printed on the button of this kind of pad.
std::string PadSymbol(const Input& input) {
    const auto type = static_cast<SDL_GamepadType>(g_padType.load());
    const bool playstation = type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
    const bool nintendo = type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO || type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR;
    const auto named = [&](const char* xbox, const char* sony, const char* wii) { return std::string("pad:") + (playstation ? sony : nintendo ? wii : xbox); };
    if (input.kind == Input::Axis) {
        switch (input.code) {
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return named("LT", "L2", "ZL");
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return named("RT", "R2", "ZR");
        case SDL_GAMEPAD_AXIS_LEFTX: case SDL_GAMEPAD_AXIS_LEFTY: return "stick:L";
        default: return "stick:R";
        }
    }
    const auto button = static_cast<SDL_GamepadButton>(input.code);
    switch (SDL_GetGamepadButtonLabelForType(type, button)) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "pad:A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "pad:B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return "pad:X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return "pad:Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "pad:cross";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "pad:circle";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "pad:square";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "pad:triangle";
    default: break;
    }
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return "pad:A"; // a pad SDL knows nothing about
    case SDL_GAMEPAD_BUTTON_EAST: return "pad:B";
    case SDL_GAMEPAD_BUTTON_WEST: return "pad:X";
    case SDL_GAMEPAD_BUTTON_NORTH: return "pad:Y";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return named("LB", "L1", "L");
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return named("RB", "R1", "R");
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return named("LS", "L3", "LS");
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return named("RS", "R3", "RS");
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "pad:dpu";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "pad:dpd";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "pad:dpl";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "pad:dpr";
    case SDL_GAMEPAD_BUTTON_START: return "pad:start";
    case SDL_GAMEPAD_BUTTON_BACK: return "pad:back";
    default: return {};
    }
}

std::string KeySymbol(const Input& input) {
    if (input.kind == Input::Wheel) return {};
    if (input.kind == Input::Mouse) {
        static constexpr const char* kButtons[] = {"", "mouse:left", "mouse:middle", "mouse:right", "mouse:4", "mouse:5"};
        return kButtons[input.code];
    }
    static constexpr std::pair<std::string_view, const char*> kFaces[] = {
        {"Return", "<enter>"}, {"Keypad Enter", "<enter>"}, {"Space", "<space>"}, {"Left Shift", "<shift>"}, {"Right Shift", "<shift>"},
        {"Up", "<up>"}, {"Down", "<down>"}, {"Left", "<left>"}, {"Right", "<right>"}, {"Escape", "ESC"}, {"Backspace", "<left>"},
        {"Left Ctrl", "Ctrl"}, {"Right Ctrl", "Ctrl"}, {"Left Alt", "ALT"}, {"Right Alt", "ALT"}, {"Home", "HOME"}, {"End", "END"},
        {"Delete", "DEL"}, {"Insert", "INS"}, {"PageUp", "PGUP"}, {"PageDown", "PGDN"}, {"CapsLock", "CAPS"},
    };
    const std::string name = Name(input);
    for (const auto& [key, face] : kFaces) if (name == key) {
        std::string text = face == std::string_view("Ctrl") ? Tr("Ctrl") : face;
        if (text[0] != '<') std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return "key:" + text;
    }
    std::string text = name.starts_with("Keypad ") ? name.substr(7) : name.substr(0, 4);
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return "key:" + text;
}

std::vector<Input> ParseList(Device device, std::string_view text) {
    std::vector<Input> result;
    while (!text.empty()) {
        const size_t end = text.find(" | ");
        if (const auto input = Parse(device, std::string(text.substr(0, end)))) result.push_back(*input);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 3);
    }
    return result;
}

std::string FormatList(const std::vector<Input>& inputs) {
    std::string text;
    for (const Input& input : inputs) text += (text.empty() ? "" : " | ") + Name(input);
    return text;
}

std::string ConfigKey(Device device, size_t action) {
    return std::string(device == Device::Gamepad ? "pad_" : "key_") + kActions[action].key;
}

const char* Default(Device device, size_t action) {
    const Action& a = kActions[action];
    return device == Device::Keyboard ? a.keyboard : g_modern ? a.modern : a.shown;
}

Bindings& Of(Device device) { return device == Device::Gamepad ? g_pad : g_keys; }

void LoadLocked() {
    if (g_loaded) return;
    g_loaded = true;
    g_modern = RuntimeConfigFile::Control("layout").value_or("shown") == "modern";
    g_mouse = RuntimeConfigFile::Control("mouse").value_or("on") != "off";
    if (const auto text = RuntimeConfigFile::Control("mouse_sensitivity")) {
        const float value = std::strtof(text->c_str(), nullptr);
        if (value > 0) g_sensitivity = std::clamp(value, 0.25f, 4.0f);
    }
    for (const Device device : {Device::Gamepad, Device::Keyboard}) {
        for (size_t i = 0; i < kActions.size(); ++i) {
            Of(device)[i] = ParseList(device, RuntimeConfigFile::Control(ConfigKey(device, i)).value_or(Default(device, i)));
        }
    }
}

// Only changes are written, so better defaults later still reach the player.
void StoreLocked(Device device, size_t action, std::vector<Input> inputs) {
    Of(device)[action] = std::move(inputs);
    ++g_changes;
    const std::string text = FormatList(Of(device)[action]);
    RuntimeConfigFile::SetControl(ConfigKey(device, action),
                                  text == FormatList(ParseList(device, Default(device, action))) ? std::nullopt : std::optional(text));
}

void FinishCapture(const Input& input) {
    std::lock_guard lock(g_mutex);
    LoadLocked();
    // One input, one action: take it away from whatever had it.
    for (size_t i = 0; i < kActions.size(); ++i) {
        std::vector<Input> left = Of(g_captureDevice)[i];
        const auto same = [&](const Input& o) { return o.kind == input.kind && o.code == input.code && o.sign == input.sign; };
        if (i != g_captureAction && std::erase_if(left, same) != 0) StoreLocked(g_captureDevice, i, left);
    }
    StoreLocked(g_captureDevice, g_captureAction, {input});
    g_capturing = false;
}

bool Held(const Input& input, SDL_Gamepad* pad, const bool* keys, int keyCount, SDL_MouseButtonFlags mouse) {
    switch (input.kind) {
    case Input::Button: return pad != nullptr && SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(input.code));
    case Input::Axis: return pad != nullptr && SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(input.code)) * input.sign / 32767.0f > kAxisPressed;
    case Input::Key: return keys != nullptr && input.code < keyCount && keys[input.code];
    case Input::Mouse: return (mouse & SDL_BUTTON_MASK(input.code)) != 0;
    case Input::Wheel: return false;
    }
    return false;
}
} // namespace

uint32_t HeldGamepad(SDL_Gamepad* pad) {
    std::lock_guard lock(g_mutex);
    LoadLocked();
    uint32_t controls = 0;
    for (size_t i = 0; i < kActions.size(); ++i) {
        for (const Bindings* list : {&g_pad, &g_keys})
            for (const Input& input : (*list)[i]) if (Held(input, pad, nullptr, 0, 0)) controls |= kActions[i].control;
    }
    return controls;
}

uint32_t HeldKeyboard() {
    std::lock_guard lock(g_mutex);
    LoadLocked();
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    const SDL_MouseButtonFlags mouse = g_captured ? SDL_GetMouseState(nullptr, nullptr) : 0;
    const int wheel = g_wheel.exchange(0);
    uint32_t controls = 0;
    for (size_t i = 0; i < kActions.size(); ++i) {
        for (const Bindings* list : {&g_keys, &g_pad})
            for (const Input& input : (*list)[i]) {
                if (input.kind == Input::Wheel) {
                    if (wheel == input.code) controls |= kActions[i].control;
                } else if (Held(input, nullptr, keys, count, mouse)) {
                    controls |= kActions[i].control;
                }
            }
    }
    return controls;
}

MenuKeys HeldMenuKeys(SDL_Gamepad* pad) {
    MenuKeys result;
    if (pad != nullptr) {
        result.padSouth = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH);
        result.padEast = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST);
    }
    int count = 0;
    if (const bool* keys = SDL_GetKeyboardState(&count); keys != nullptr && count > SDL_SCANCODE_UP) {
        result.enter = keys[SDL_SCANCODE_RETURN];
        result.up = keys[SDL_SCANCODE_UP];
        result.down = keys[SDL_SCANCODE_DOWN];
        result.left = keys[SDL_SCANCODE_LEFT];
        result.right = keys[SDL_SCANCODE_RIGHT];
    }
    return result;
}

bool ModernLayout() { std::lock_guard lock(g_mutex); LoadLocked(); return g_modern; }

void SetModernLayout(bool modern) {
    {
        std::lock_guard lock(g_mutex);
        LoadLocked();
        g_modern = modern;
        RuntimeConfigFile::SetControl("layout", modern ? "modern" : "shown");
    }
    ResetBindings(Device::Gamepad);
}

std::string Binding(Device device, size_t action) { std::lock_guard lock(g_mutex); LoadLocked();
    std::string text;
    for (const Input& input : Of(device)[action]) text += (text.empty() ? "" : " / ") + Label(input);
    return text;
}

void ResetBindings(Device device) {
    std::lock_guard lock(g_mutex);
    LoadLocked();
    for (size_t i = 0; i < kActions.size(); ++i) {
        const auto inputs = ParseList(device, Default(device, i));
        if (RuntimeConfigFile::Control(ConfigKey(device, i))) StoreLocked(device, i, inputs);
        else Of(device)[i] = inputs;
    }
    ++g_changes;
}

std::string PromptSymbol(Device device, uint32_t control) {
    std::lock_guard lock(g_mutex);
    LoadLocked();
    for (size_t i = 0; i < kActions.size(); ++i) {
        if (kActions[i].control != control) continue;
        for (const Bindings* list : {&Of(device), &Of(device == Device::Gamepad ? Device::Keyboard : Device::Gamepad)}) {
            for (const Input& input : (*list)[i]) {
                if (device == Device::Gamepad) {
                    if (input.kind != Input::Button && input.kind != Input::Axis) continue;
                } else {
                    if (input.kind != Input::Key && input.kind != Input::Mouse) continue;
                    if (input.kind == Input::Mouse && !g_mouse) continue;
                }
                const std::string symbol = device == Device::Gamepad ? PadSymbol(input) : KeySymbol(input);
                if (!symbol.empty()) return symbol;
            }
        }
    }
    return {};
}

std::string PadButtonSymbol(bool south) { return PadSymbol({Input::Button, south ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST}); }
bool SetPadType(int type) { return g_padType.exchange(type) != type; }
uint32_t BindingChanges() { return g_changes; }

void ClearBinding(Device device, size_t action) { std::lock_guard lock(g_mutex); LoadLocked(); StoreLocked(device, action, {}); }

bool MouseEnabled() { std::lock_guard lock(g_mutex); LoadLocked(); return g_mouse; }
void SetMouseEnabled(bool enabled) {
    std::lock_guard lock(g_mutex);
    LoadLocked();
    g_mouse = enabled;
    ++g_changes;
    RuntimeConfigFile::SetControl("mouse", enabled ? "on" : "off");
}
float MouseSensitivity() { std::lock_guard lock(g_mutex); LoadLocked(); return g_sensitivity; }
void SetMouseSensitivity(float value) {
    std::lock_guard lock(g_mutex);
    LoadLocked();
    g_sensitivity = std::clamp(value, 0.25f, 4.0f);
    char text[16];
    std::snprintf(text, sizeof(text), "%.2f", g_sensitivity);
    RuntimeConfigFile::SetControl("mouse_sensitivity", text);
}

void StartCapture(Device device, size_t action) { g_captureDevice = device; g_captureAction = action; g_capturing = true; }
void CancelCapture() { g_capturing = false; }
bool Capturing() { return g_capturing; }

void HandleEvent(const SDL_Event& event, bool menuOpen) {
    if (g_capturing) {
        const bool pad = g_captureDevice == Device::Gamepad;
        if (pad && event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) FinishCapture({Input::Button, event.gbutton.button});
        if (pad && event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs(static_cast<int>(event.gaxis.value)) > kAxisCaptured &&
            event.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTX && event.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY) {
            FinishCapture({Input::Axis, event.gaxis.axis, event.gaxis.value < 0 ? -1 : 1});
        }
        if (!pad && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode != SDL_SCANCODE_F10 &&
            event.key.scancode != SDL_SCANCODE_F1) FinishCapture({Input::Key, event.key.scancode});
        if (!pad && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button <= 5) FinishCapture({Input::Mouse, event.button.button});
        return;
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL) {
        if (menuOpen) g_wheel.store(0);
        else if (event.wheel.y > 0) g_wheel.store(-1);
        else if (event.wheel.y < 0) g_wheel.store(1);
        return;
    }
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && !menuOpen && !g_captured && MouseEnabled()) {
        if (SDL_Window* window = SDL_GetWindowFromID(event.button.windowID)) {
            g_captured = SDL_SetWindowRelativeMouseMode(window, true);
            g_motionFrom = SDL_GetTicks() + 100; // taking the mouse may report a jump
        }
    }
    if (event.type == SDL_EVENT_MOUSE_MOTION && g_captured && SDL_GetTicks() > g_motionFrom) {
        std::lock_guard lock(g_motionMutex);
        g_motionX += event.motion.xrel;
        g_motionY += event.motion.yrel;
    }
}

void UpdateMouseCapture(bool menuOpen) {
    if (menuOpen) g_wheel.store(0);
    if (!g_captured || (!menuOpen && MouseEnabled() && SDL_GetKeyboardFocus() != nullptr)) return;
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    for (int i = 0; i < count; ++i) SDL_SetWindowRelativeMouseMode(windows[i], false);
    SDL_free(windows);
    g_captured = false;
}

std::pair<float, float> TakeMouseMotion() {
    std::lock_guard lock(g_motionMutex);
    return {std::exchange(g_motionX, 0.0f), std::exchange(g_motionY, 0.0f)};
}

} // namespace Controls
