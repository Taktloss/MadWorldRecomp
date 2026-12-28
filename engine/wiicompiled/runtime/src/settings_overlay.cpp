#include "wide_screen.h"
#include "settings_overlay.h"
#include "settings_scale.h"
#include "present_filter.h"
#include "setup_menu.h"
#include "mods.h"
#include "gx_worker.h"
#include "audio_backend.h"
#include "controls.h"
#include "prompts.h"
#include "aurora_events.h"
#include "controller_button_names.h"
#include "controller_mapping_wizard.h"
#include "cheats.h"
#include "debug_rooms.h"
#include "game_files.h"
#include "input_bindings.h"
#include "menu_text.h"
#include "motion_trick.h"
#include "hle_stubs.h"
#include "music_attenuation.h"
#include "nand_path.h"
#include "perf_stats.h"
#include "pacing_warning.h"
#include "runtime_config.h"
#include "runtime_log.h"
#include "wiimote_host.h"

#include <imgui.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_misc.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_timer.h>

#include <array>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <initializer_list>
#include <limits>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shellapi.h>
#endif

#include <dolphin/pad.h>

extern "C" void PAD_HLE_SetRumbleEnabled(bool enabled);
#include <dolphin/vi.h>
#include <aurora/aurora.h>
#include <aurora/gfx.h>

extern "C" int g_gxFrameCount;

// Defined in runtime/src/hle/audio/ax_mix.cpp. That header is private to the HLE
// directory and is not on this target's include path.
namespace AxDspHle {
void SetMixWorkerEnabled(bool enabled);
}

namespace settings_overlay {
namespace {

const char* GraphicsApiDisplayName() {
    switch (aurora_get_backend()) {
    case BACKEND_D3D11: return "Direct3D 11";
    case BACKEND_D3D12: return "Direct3D 12";
    case BACKEND_METAL: return "Metal";
    case BACKEND_VULKAN: return "Vulkan";
    case BACKEND_OPENGL: return "OpenGL";
    case BACKEND_OPENGLES: return "OpenGL ES";
    case BACKEND_WEBGPU: return "WebGPU";
    case BACKEND_NULL: return "Null";
    case BACKEND_AUTO: return "Automatic";
    }
    return "Unknown";
}

bool g_topBarVisible = false;
int g_setupPage = 0;
bool g_setupOpened = false;
bool g_popupOpen = false;
std::atomic_int g_requestedSetupPage{-1};
bool g_exitPromptOpen = false;
bool g_restartPromptOpen = false;
bool g_rumbleEnabled = RuntimeConfigFile::RumbleEnabled(true);
int g_controllerPort = 0;
float g_resolutionScale = RuntimeConfigFile::ResolutionMultiplier(1.0f);
int g_audioVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::AudioVolume(1.0f) * 100.0f));
int g_musicVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::MusicVolume(1.0f) * 100.0f));
int g_soundEffectsVolumePercent =
    static_cast<int>(std::lround(RuntimeConfigFile::SoundEffectsVolume(1.0f) * 100.0f));
int g_remoteSpeakerPercent = static_cast<int>(std::lround(RuntimeConfigFile::RemoteSpeakerVolume() * 100.0f));
int g_uiVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::UiVolume(1.0f) * 100.0f));
int g_voicesVolumePercent = static_cast<int>(std::lround(RuntimeConfigFile::VoicesVolume(1.0f) * 100.0f));
bool g_audioMuted = RuntimeConfigFile::AudioMuted(false);
int32_t g_muteHotkey = RuntimeConfigFile::MuteHotkey(SDL_SCANCODE_BACKSLASH);
bool g_audioMixWorker = RuntimeConfigFile::AudioMixWorkerEnabled(true);
bool g_attenuateMusicWhenMediaPlays = RuntimeConfigFile::AttenuateMusicWhenMediaPlays(false);
uint32_t g_pictureFps = RuntimeConfigFile::PictureFps();
bool g_ownPictureFps = false, g_ownResolution = false; // the slider instead of a value from the list
bool g_filesOpen = false; // the start menu's page "GAME FILES"
int g_displayMode = [] {
    const std::string mode = RuntimeConfigFile::DisplayMode("windowed");
    if (mode == "borderless") {
        return static_cast<int>(AURORA_DISPLAY_MODE_BORDERLESS);
    }
    if (mode == "exclusive") {
        return static_cast<int>(AURORA_DISPLAY_MODE_EXCLUSIVE);
    }
    return static_cast<int>(AURORA_DISPLAY_MODE_WINDOWED);
}();
bool g_skipUnreadyPipelines = RuntimeConfigFile::SkipUnreadyPipelines(true);
bool g_precompileShaders = RuntimeConfigFile::PrecompileShaders(true);
bool g_showStartMenu = RuntimeConfigFile::StartMenu();
bool g_skipStrapScreen = RuntimeConfigFile::SkipStrapScreen();
bool g_smaa = RuntimeConfigFile::Get().smaa.value_or(false);
bool g_fsr1 = RuntimeConfigFile::Get().fsr1.value_or(false);
float g_sharpness = RuntimeConfigFile::Get().sharpness.value_or(0.0f);
bool g_vsync = RuntimeConfigFile::Vsync();
bool g_disableCopyFilter = RuntimeConfigFile::DisableCopyFilter(true);
bool g_showFps = RuntimeConfigFile::ShowFps(true);
// The debug overlay is a hidden option: only `[video] debug_options = true` shows it, and without
// that it stays off even if debug_overlay was saved as true earlier.
const bool g_debugOptions = RuntimeConfigFile::DebugOptions(false);
bool g_debugOverlay = g_debugOptions && RuntimeConfigFile::DebugOverlay(false);
bool g_lateTickStart = RuntimeConfigFile::LateTickStart(false);
bool g_vblankPacedPresents = RuntimeConfigFile::VblankPacedPresents(false);
bool g_forceAspect = RuntimeConfigFile::ForceAspectEnabled();
int g_displaysToEdge = RuntimeConfigFile::DisplaysToEdge();
bool g_originalCutscenes = RuntimeConfigFile::OriginalCutscenes();
bool g_widescreen = RuntimeConfigFile::WidescreenEnabled(true);
#if defined(__APPLE__)
bool g_metalFxSpatialUpscaling = RuntimeConfigFile::MetalFxSpatialUpscaling(false);
#endif
std::array<int32_t, PAD_MAX_CONTROLLERS> g_configuredControllerIndices = [] {
    std::array<int32_t, PAD_MAX_CONTROLLERS> indices{};
    indices.fill(std::numeric_limits<int32_t>::min());
    return indices;
}();

using ControllerNames::kNativeButtons;
using ControllerNames::NativeButtonItem;
constexpr const auto& kControllerButtons = ControllerNames::kGameCubeButtons;
// Per-port bindings persist as [controller] "<key>_<port + 1>"; keep the config side's port
// count honest against the pad layer's channel count.
static_assert(RuntimeConfigFile::kControllerPortCount == PAD_MAX_CONTROLLERS);

// Classic Controller Pro layout, indexed like kControllerButtons: the SNES-style
// diamond (A right, B bottom, X top, Y left) with digital bumpers driving the GC
// triggers and Z on Back/Select (the same home the NSO GC default gives it).
constexpr std::array<const char*, PAD_BUTTON_COUNT> kClassicProPreset = {
    "east",           // A
    "south",          // B
    "north",          // X
    "west",           // Y
    "start",          // Start
    "back",           // Z
    "left_shoulder",  // L
    "right_shoulder", // R
    "dpad_up", "dpad_down", "dpad_left", "dpad_right",
};

// PlayStation layout: bumpers drive the GC triggers, Z moves to Create/Share.
constexpr std::array<const char*, PAD_BUTTON_COUNT> kPlayStationPreset = {
    "south", "east", "west", "north", "start", "back",
    "left_shoulder", "right_shoulder",
    "dpad_up", "dpad_down", "dpad_left", "dpad_right",
};

struct ResolutionItem {
    const char* label;
    float scale;
};

using Clock = std::chrono::steady_clock;

constexpr auto kCursorAutoHideDelay = std::chrono::seconds(5);
Clock::time_point g_lastMouseActivity{Clock::now()};
bool g_cursorHidden = false;

constexpr std::array<std::string_view, 3> kDisplayModeConfigNames = {
    "windowed", "borderless", "exclusive",
};

bool g_precompiling = false;
bool g_precompileSkipped = false;
bool g_startMenu = false; // the menu before the game, or the settings opened from it
uint64_t g_presentedFrame = 0;
std::atomic_bool g_strapInputAccepted = false;
std::atomic_uint64_t g_startupDismissFrame = UINT64_MAX;
constexpr uint64_t kStrapTransitionCoverFrames = 60;
std::atomic_bool g_bootShadersReady = false;
Clock::time_point g_bootShaderWaitStart{};
constexpr auto kBootShaderWaitLimit = std::chrono::minutes(3);

constexpr std::array<ResolutionItem, 8> kResolutions = {{
    {"Auto (window size)", 0.0f}, {"Native (1x)", 1.0f}, {"1.5x", 1.5f}, {"2x", 2.0f},
    {"3x", 3.0f}, {"4x", 4.0f}, {"6x", 6.0f}, {"8x", 8.0f},
}};

constexpr uint32_t kMostPictureFps = 360; // more is not possible, see set_frame_interpolation_fps in Aurora
constexpr std::array<uint32_t, 11> kPictureFps{RuntimeConfigFile::kPictureFpsLikeScreen, 0, 60, 90, 120, 144, 165, 180, 240, 300, kMostPictureFps};

// Pictures per second, 0 for only those the game draws itself.
uint32_t PictureFps() {
    if (g_pictureFps != RuntimeConfigFile::kPictureFpsLikeScreen) return g_pictureFps;
    const double screen = aurora_get_display_refresh_rate(); // 0 while unknown
    return static_cast<uint32_t>(std::clamp(std::round(screen), 60.0, 360.0));
}

// Again now and then: the window may have moved to another screen.
void ApplyPictureFps() {
    const uint32_t fps = PictureFps();
    if (fps == aurora_get_frame_interpolation_fps()) return;
    GX_SYNC_INLINE();
    aurora_set_frame_interpolation_fps(fps);
}

constexpr float kMostScaleAtHighRates = 4.0f;

bool IsHighResolutionScale(float scale) {
    return scale > kMostScaleAtHighRates;
}

bool IsHighFrameRateMode() {
    return g_pictureFps > 60;
}

void SetResolutionScale(float scale) {
    GX_SYNC_INLINE();
    g_resolutionScale = scale;
    VISetFrameBufferScale(scale);
    RuntimeConfigFile::SetResolutionMultiplier(scale);
}

void LimitResolutionForFrameRate() {
    if (IsHighFrameRateMode() && IsHighResolutionScale(g_resolutionScale)) {
        SetResolutionScale(kMostScaleAtHighRates);
    }
}

using ControllerNames::FindNativeButton;

uint32_t ConfiguredNativeButton(const NativeButtonItem& item, const std::string& token) {
    if (!PADIsAxisButton(item.nativeButton)) return item.nativeButton;
    const size_t separator = token.find('@');
    if (separator == std::string::npos) return item.nativeButton;
    uint32_t threshold = 0;
    const char* end = token.data() + token.size();
    const auto parsed = std::from_chars(token.data() + separator + 1, end, threshold);
    if (parsed.ec != std::errc{} || parsed.ptr != end || threshold < 1 || threshold > 100)
        return item.nativeButton;
    return PADAxisButtonIdentity(item.nativeButton) | (threshold << 8);
}

struct ControllerBindingPair {
    std::string primary;
    std::string secondary;
};


// Config values hold up to two comma-separated button names ("dpad_up" or
// "dpad_up,left_shoulder"); pressing either one counts as the GC button.
ControllerBindingPair SplitControllerBinding(const std::string& value) {
    const size_t comma = value.find(',');
    if (comma == std::string::npos) {
        return {ControllerNames::TrimToken(value), {}};
    }
    return {ControllerNames::TrimToken(value.substr(0, comma)), ControllerNames::TrimToken(value.substr(comma + 1))};
}

using ControllerNames::NativeButtonForValue;

std::string NativeBindingConfig(uint32_t binding) {
    std::string value = NativeButtonForValue(binding).configName;
    if (PADIsAxisButton(binding)) value += '@' + std::to_string(PADAxisButtonThreshold(binding));
    return value;
}


void SetTopBarVisible(bool visible) {
    if (g_topBarVisible == visible) {
        return;
    }
    g_topBarVisible = visible;
    g_setupOpened = visible;
    ImGuiIO& io = ImGui::GetIO();
    constexpr ImGuiConfigFlags kNavigation = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.ConfigFlags = visible ? io.ConfigFlags | kNavigation : io.ConfigFlags & ~kNavigation;
}

void ApplyConfiguredMappings() {
    for (uint32_t port = 0; port < PAD_MAX_CONTROLLERS; ++port) {
        const int32_t controllerIndex = PADGetIndexForPort(port);
        if (controllerIndex == g_configuredControllerIndices[port]) {
            continue;
        }
        g_configuredControllerIndices[port] = controllerIndex;
        if (controllerIndex < 0) {
            continue;
        }
        // The [controller] bindings are positional and describe whatever pad the
        // user set them up with (usually an Xbox layout: a = south), so they are
        // per-port overrides over a shared fallback. A Wii U Pro Controller has a
        // fixed, known layout (A on the east position) that aurora already maps
        // by name; applying configured bindings on top swaps A/B and X/Y.
        if (const char* name = PADGetNameForControllerIndex(static_cast<uint32_t>(controllerIndex));
            name != nullptr && std::string_view(name).find("Wii U Pro") != std::string_view::npos) {
            continue;
        }

        uint32_t count = 0;
        if (PADGetButtonMappings(port, &count) == nullptr || count != PAD_BUTTON_COUNT) {
            continue;
        }
        for (size_t i = 0; i < kControllerButtons.size(); ++i) {
            const auto& configured = RuntimeConfigFile::PortControllerButton(port, i);
            if (!configured) {
                continue;
            }
            const ControllerBindingPair binding = SplitControllerBinding(*configured);
            if (const NativeButtonItem* native = FindNativeButton(binding.primary)) {
                PADSetButtonMapping(port, PADButtonMapping{ConfiguredNativeButton(*native, binding.primary), kControllerButtons[i].padButton});
            } else {
                RT_LOG(RT_TAG_CONFIG) << "Unknown controller." << kControllerButtons[i].configKey
                          << " button '" << binding.primary << "'" << std::endl;
            }
            uint32_t altNative = PAD_NATIVE_BUTTON_INVALID;
            if (!binding.secondary.empty()) {
                if (const NativeButtonItem* native = FindNativeButton(binding.secondary)) {
                    altNative = ConfiguredNativeButton(*native, binding.secondary);
                } else {
                    RT_LOG(RT_TAG_CONFIG) << "Unknown controller." << kControllerButtons[i].configKey
                              << " secondary button '" << binding.secondary << "'" << std::endl;
                }
            }
            PADSetAltButtonMapping(port, PADButtonMapping{altNative, kControllerButtons[i].padButton});
        }
    }
}

bool g_wiiRemotesEnabled = RuntimeConfigFile::WiiRemotesEnabled();
const bool g_wiiRemotesAtLaunch = g_wiiRemotesEnabled;
bool g_wiiRemotesSaveFailed = false;
bool g_wiiAutoPair = RuntimeConfigFile::WiiAutoPairEnabled(true);
bool g_wiiSensorBarAbove = RuntimeConfigFile::WiiSensorBarAbove(false);
int g_wiiIrSensitivity = RuntimeConfigFile::WiiIrSensitivity(3);


float Scaled(float size) {
    return size * ImGui::GetIO().FontGlobalScale;
}

void CenterPrompt() {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
}

// A list of fixed choices, shown in the menu's language.
bool ChoiceCombo(const char* label, int* choice, std::initializer_list<const char*> items) {
    const int count = static_cast<int>(items.size());
    if (!setup_menu::BeginChoice(label, *choice >= 0 && *choice < count ? Tr(items.begin()[*choice]) : "")) return false;
    bool changed = false;
    for (int i = 0; i < count; ++i) {
        if (ImGui::Selectable(Tr(items.begin()[i]), i == *choice) && i != *choice) {
            *choice = i;
            changed = true;
        }
        if (i == *choice) ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
    return changed;
}

void PushMenuTextWrap() {
    ImGui::PushTextWrapPos(0.0f);
}

std::string WiiRemoteLabel(const Wiimote::SlotInfo& info) {
    std::string label = info.model;
    if (!info.extension.empty()) {
        label += " + " + info.extension;
    }
    return label;
}

// Pairing, the console's Wii Remote settings and the driver switch; applies to every remote.
void DrawWiiRemoteSetup() {
    if (!ImGui::CollapsingHeader(Tr("Wii Remote setup (Bluetooth)"))) {
        return;
    }
    ImGui::Indent();
    PushMenuTextWrap();
    const std::string notice = Wiimote::PlatformNotice();
    if (!notice.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), "%s", Tr(notice.c_str()));
    }
    const Wiimote::PairingInfo pairing = Wiimote::Pairing();
    if (pairing.supported) {
        ImGui::TextUnformatted(Tr("Press the red SYNC button (or 1 and 2) on the Wii Remote, like on a Wii."));
        ImGui::TextDisabled(Tr("Paired before? Just press any button on it."));
    } else if (g_wiiRemotesEnabled) {
        ImGui::TextUnformatted(Tr("Pair the Wii Remote in your system's Bluetooth settings, then press any button on it."));
    }
    ImGui::PopTextWrapPos();
    ImGui::BeginDisabled(!pairing.supported);
    if (ImGui::Button(Tr("Pair a Wii Remote"))) {
        Wiimote::StartPairing();
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(Tr("Searches for a minute, like pressing SYNC on the console."));
    }
    ImGui::SameLine();
    if (pairing.searching) {
        ImGui::TextDisabled(Tr("Searching..."));
    } else if (!pairing.status.empty()) {
        ImGui::TextDisabled("%s", Tr(pairing.status.c_str()));
    }
    if (const size_t waiting = Wiimote::WaitingRemotes(); waiting != 0) {
        ImGui::TextDisabled(Tr("More Wii Remotes connected: %zu. They join when a player leaves."), waiting);
    }
    if (setup_menu::Toggle(Tr("Look for Wii Remotes automatically"), &g_wiiAutoPair)) {
        RuntimeConfigFile::SetWiiAutoPairEnabled(g_wiiAutoPair);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(Tr("While no Wii Remote is connected, keep searching for one in pairing mode.\n"
                          "Searching can briefly disturb Bluetooth headphones."));
    }
    int sensorBar = g_wiiSensorBarAbove ? 1 : 0;
    if (ChoiceCombo(Tr("Sensor bar"), &sensorBar, {"Below TV", "Above TV"})) {
        g_wiiSensorBarAbove = sensorBar == 1;
        RuntimeConfigFile::SetWiiSensorBarAbove(g_wiiSensorBarAbove);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(Tr("Takes effect the next time the game starts."));
    }
    if (setup_menu::Slider(Tr("Pointer sensitivity"), &g_wiiIrSensitivity, 1, 5, "%d", ImGuiSliderFlags_AlwaysClamp)) {
        RuntimeConfigFile::SetWiiIrSensitivity(g_wiiIrSensitivity);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(Tr("The sensor bar sensitivity from the Wii settings.\nTakes effect the next time the game starts."));
    }
    if (setup_menu::Toggle(Tr("Use Wii Remotes"), &g_wiiRemotesEnabled)) {
        g_wiiRemotesSaveFailed = !RuntimeConfigFile::SetWiiRemotesEnabled(g_wiiRemotesEnabled);
        if (g_wiiRemotesSaveFailed) g_wiiRemotesEnabled = !g_wiiRemotesEnabled;
        g_restartPromptOpen = g_wiiRemotesEnabled != g_wiiRemotesAtLaunch && !g_wiiRemotesSaveFailed;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(Tr("Takes effect after restarting the game. Turn this off to use a Wii U Pro Controller as a gamepad."));
    }
    if (g_wiiRemotesSaveFailed) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), Tr("Could not save this setting to Config.toml."));
    }
    if (g_wiiRemotesEnabled != g_wiiRemotesAtLaunch) {
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), Tr("Restart the game to apply this change."));
    }
    ImGui::Unindent();
}

// The Wii Remote the game has on this player's channel.
void DrawWiiRemoteDetails(uint32_t port, const Wiimote::SlotInfo& info) {
    ImGui::Text("%s", WiiRemoteLabel(info).c_str());
    if (info.battery >= 0) {
        ImGui::SameLine();
        ImGui::TextDisabled(Tr("Battery %d/4"), info.battery);
    }
    PushMenuTextWrap();
    if (info.asleep) {
        ImGui::TextUnformatted(Tr("Disconnected by the game. Press any button on it to reconnect."));
    } else if (info.link == Bluetooth::LinkState::Ready) {
        ImGui::TextUnformatted(Tr("The game reads it like a real Wii Remote. Nothing to set up."));
    } else {
        ImGui::TextUnformatted(Tr("Connecting to the game..."));
    }
    ImGui::PopTextWrapPos();
    if (!info.asleep && ImGui::Button(Tr("Disconnect"))) {
        Wiimote::Disconnect(port);
    }
}

const char* KeyBindingName(int scancode) {
    switch (scancode) {
    case PAD_KEY_MOUSE_LEFT: return "Mouse left";
    case PAD_KEY_MOUSE_RIGHT: return "Mouse right";
    case PAD_KEY_MOUSE_MIDDLE: return "Mouse middle";
    case PAD_KEY_MOUSE_X1: return "Mouse side 1";
    case PAD_KEY_MOUSE_X2: return "Mouse side 2";
    case PAD_KEY_INVALID: return "Unmapped";
    default:
        return scancode >= 0 && scancode < SDL_SCANCODE_COUNT
            ? SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode)) : "Unknown";
    }
}

enum class RebindKind { KeyboardButton, KeyboardAxis, Controller, MuteHotkey };
struct RebindState {
    bool active = false;
    bool openPopup = false;
    RebindKind kind{};
    uint32_t port = 0;
    uint16_t target = 0;
    bool secondary = false;
    SDL_JoystickID instance = 0;
    Clock::time_point deadline{};
    std::string label;
    std::array<bool, SDL_SCANCODE_COUNT> keys{};
    uint32_t mouse = 0;
    std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> buttons{};
    std::array<bool, SDL_GAMEPAD_AXIS_COUNT> axesReady{};
} g_rebind;
std::string g_bindingLabel;
Controls::Device g_bindingDevice{};
size_t g_bindingAction = 0;
int g_bindingDelay = -1;
Clock::time_point g_bindingDeadline{};

void BeginRebind(RebindKind kind, uint16_t target, const char* label, bool secondary = false) {
    g_rebind = {};
    g_rebind.active = true;
    g_rebind.openPopup = true;
    g_rebind.kind = kind;
    g_rebind.port = static_cast<uint32_t>(g_controllerPort);
    g_rebind.target = target;
    g_rebind.secondary = secondary;
    g_rebind.label = label;
    g_rebind.deadline = Clock::now() + std::chrono::seconds(10);
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    std::copy_n(keys, std::min(count, static_cast<int>(g_rebind.keys.size())), g_rebind.keys.begin());
    g_rebind.mouse = SDL_GetMouseState(nullptr, nullptr);
    const int index = PADGetIndexForPort(g_rebind.port);
    if (kind == RebindKind::Controller && index >= 0) {
        if (auto* pad = PADGetSDLGamepadForIndex(index)) {
            g_rebind.instance = SDL_GetGamepadID(pad);
            for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i)
                g_rebind.buttons[i] = SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(i));
            for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i)
                g_rebind.axesReady[i] = std::abs(static_cast<int>(SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(i)))) < 8000;
        }
    }
}

void CompleteRebind(uint32_t value) {
    const auto& capture = g_rebind;
    if (capture.kind == RebindKind::Controller) {
        const int index = PADGetIndexForPort(capture.port);
        auto* pad = index >= 0 ? PADGetSDLGamepadForIndex(index) : nullptr;
        if (pad == nullptr || SDL_GetGamepadID(pad) != capture.instance) {
            g_rebind.active = false;
            return;
        }
        if (capture.secondary) PADSetAltButtonMapping(capture.port, {value, capture.target});
        else PADSetButtonMapping(capture.port, {value, capture.target});
        uint32_t count = 0, altCount = 0;
        auto* primary = PADGetButtonMappings(capture.port, &count);
        auto* alternate = PADGetAltButtonMappings(capture.port, &altCount);
        uint32_t primaryValue = PAD_NATIVE_BUTTON_INVALID, alternateValue = PAD_NATIVE_BUTTON_INVALID;
        for (uint32_t i = 0; i < count; ++i)
            if (primary[i].padButton == capture.target) primaryValue = primary[i].nativeButton;
        for (uint32_t i = 0; i < altCount; ++i)
            if (alternate[i].padButton == capture.target) alternateValue = alternate[i].nativeButton;
        std::string config = NativeBindingConfig(primaryValue);
        if (alternateValue != PAD_NATIVE_BUTTON_INVALID) config += ',' + NativeBindingConfig(alternateValue);
        for (size_t i = 0; i < kControllerButtons.size(); ++i)
            if (kControllerButtons[i].padButton == capture.target)
                RuntimeConfigFile::SetPortControllerButton(capture.port, i, config);
    } else if (capture.kind == RebindKind::MuteHotkey) {
        g_muteHotkey = static_cast<int32_t>(value);
        RuntimeConfigFile::SetMuteHotkey(g_muteHotkey);
        g_rebind.active = false;
        return;
    } else if (capture.kind == RebindKind::KeyboardButton) {
        PADSetKeyButtonBinding(capture.port, {static_cast<int32_t>(value), capture.target});
    } else {
        PADSetKeyAxisBinding(capture.port, {static_cast<int32_t>(value), capture.target, 1});
    }
    PADSerializeMappings();
    g_rebind.active = false;
}

void DrawRebindPrompt() {
    if (g_rebind.openPopup) {
        ImGui::OpenPopup(Tr("Rebind input"));
        g_rebind.openPopup = false;
    }
    CenterPrompt();
    if (!ImGui::BeginPopupModal(Tr("Rebind input"), &g_rebind.active, ImGuiWindowFlags_AlwaysAutoResize)) {
        g_rebind.active = false;
        return;
    }
    if (g_rebind.active) {
        ImGui::Text(Tr("Rebind: %s"), g_rebind.label.c_str());
        ImGui::TextUnformatted(g_rebind.kind == RebindKind::Controller
            ? Tr("Press a controller button, pull a trigger, or move a stick.")
            : g_rebind.kind == RebindKind::MuteHotkey
                ? Tr("Press a keyboard key.")
                : Tr("Press a keyboard key or click a mouse button."));
        ImGui::TextUnformatted(Tr("Release any held input first. Backspace or Delete clears the mapping."));
        ImGui::TextUnformatted(Tr("Escape can be bound. F10 is reserved for settings."));
        const float remaining = std::chrono::duration<float>(g_rebind.deadline - Clock::now()).count();
        ImGui::Text(Tr("Unmapped in %d seconds"), std::max(0, static_cast<int>(std::ceil(remaining))));
        const bool clear = ImGui::Button(Tr("Clear mapping"));
        ImGui::SameLine();
        if (ImGui::Button(Tr("Cancel"))) g_rebind.active = false;
        // UI clicks must not become mouse bindings (buttons activate on release).
        const bool overControl = ImGui::IsAnyItemHovered();
        if (g_rebind.active && (clear || remaining <= 0.0f)) {
            CompleteRebind(g_rebind.kind == RebindKind::Controller ? PAD_NATIVE_BUTTON_DISABLED
                                                                  : static_cast<uint32_t>(PAD_KEY_INVALID));
        } else if (g_rebind.active && SDL_GetKeyboardFocus() != nullptr && g_rebind.kind != RebindKind::Controller) {
            int count = 0;
            const bool* keys = SDL_GetKeyboardState(&count);
            for (int i = 1; i < std::min(count, static_cast<int>(SDL_SCANCODE_COUNT)) && g_rebind.active; ++i) {
                if (keys[i] && !g_rebind.keys[i] && i != SDL_SCANCODE_F10 && i != SDL_SCANCODE_F1) CompleteRebind(i);
                g_rebind.keys[i] = keys[i];
            }
            const uint32_t mouse = SDL_GetMouseState(nullptr, nullptr);
            for (int i = 1; i <= 5 && g_rebind.active; ++i)
                if (!overControl && g_rebind.kind != RebindKind::MuteHotkey &&
                    (mouse & ~g_rebind.mouse & (1u << (i - 1))) != 0) CompleteRebind(static_cast<uint32_t>(-i - 1));
            g_rebind.mouse = mouse;
        } else if (g_rebind.active && SDL_GetKeyboardFocus() != nullptr && g_rebind.kind == RebindKind::Controller) {
            auto* pad = SDL_GetGamepadFromID(g_rebind.instance);
            if (pad != nullptr) {
                for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT && g_rebind.active; ++i) {
                    const bool pressed = SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(i));
                    if (pressed && !g_rebind.buttons[i]) CompleteRebind(i);
                    g_rebind.buttons[i] = pressed;
                }
                for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT && g_rebind.active; ++i) {
                    const int value = SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(i));
                    if (std::abs(value) < 8000) g_rebind.axesReady[i] = true;
                    if (g_rebind.axesReady[i] && std::abs(value) >= 16384)
                        CompleteRebind(PADEncodeAxisButton(i, value < 0));
                }
            }
        }
    }
    if (!g_rebind.active) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void DrawKeyBinding(const char* label, int scancode, RebindKind kind, uint16_t target,
                    float width = Scaled(220.0f)) {
    const std::string caption = std::string(KeyBindingName(scancode)) + "##binding";
    if (ImGui::Button(caption.c_str(), ImVec2(width, 0.0f))) BeginRebind(kind, target, label);
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::TextUnformatted(label);

}

void ApplyKeyboardPreset(uint32_t port) {
    const std::array<int, PAD_BUTTON_COUNT> keys = {
        PAD_KEY_MOUSE_LEFT, SDL_SCANCODE_SPACE, SDL_SCANCODE_E, SDL_SCANCODE_Q,
        SDL_SCANCODE_RETURN, PAD_KEY_MOUSE_MIDDLE, SDL_SCANCODE_LSHIFT, PAD_KEY_MOUSE_RIGHT,
        SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
    };
    for (size_t i = 0; i < keys.size(); ++i)
        PADSetKeyButtonBinding(port, {keys[i], kControllerButtons[i].padButton});
    const std::array<int, PAD_AXIS_COUNT> axes = {
        SDL_SCANCODE_D, SDL_SCANCODE_A, SDL_SCANCODE_W, SDL_SCANCODE_S,
        SDL_SCANCODE_L, SDL_SCANCODE_J, SDL_SCANCODE_I, SDL_SCANCODE_K,
        SDL_SCANCODE_LSHIFT, PAD_KEY_MOUSE_RIGHT,
    };
    uint32_t axisCount = 0;
    auto* mappings = PADGetKeyAxisBindings(port, &axisCount);
    for (uint32_t i = 0; i < axisCount; ++i)
        PADSetKeyAxisBinding(port, {axes[i], mappings[i].padAxis, 1});
    PADSerializeMappings();
}

bool KeyboardActive(uint32_t port) {
    uint32_t count = 0;
    return PADGetKeyButtonBindings(port, &count) != nullptr;
}

void SetKeyboardActive(uint32_t port, bool active) {
    if (KeyboardActive(port) == active) return;
    PADSetKeyboardActive(port, active);
    PADSerializeMappings();
    uint32_t count = 0;
    auto* buttons = PADGetKeyButtonBindings(port, &count);
    if (active && buttons != nullptr && std::all_of(buttons, buttons + count, [](const auto& binding) {
            return binding.scancode == PAD_KEY_INVALID;
        })) {
        ApplyKeyboardPreset(port);
    }
}

void DrawKeyboardSettings(uint32_t port) {
    PushMenuTextWrap();
    ImGui::TextUnformatted("Default: WASD to steer, mouse left to accelerate, Space to brake.");
    ImGui::PopTextWrapPos();
    if (!ImGui::CollapsingHeader("Customize keys")) return;
    ImGui::Indent();
    if (ImGui::Button("Reset to WASD + mouse")) ApplyKeyboardPreset(port);
    uint32_t count = 0;
    auto* buttons = PADGetKeyButtonBindings(port, &count);
    ImGui::SeparatorText("Buttons");
    for (uint32_t i = 0; buttons != nullptr && i < count; ++i) {
        ImGui::PushID(static_cast<int>(i));
        DrawKeyBinding(PADGetButtonName(buttons[i].padButton), buttons[i].scancode, RebindKind::KeyboardButton,
                       buttons[i].padButton);
        ImGui::PopID();
    }
    ImGui::SeparatorText("Sticks and triggers");
    uint32_t axisCount = 0;
    auto* axes = PADGetKeyAxisBindings(port, &axisCount);
    for (uint32_t i = 0; axes != nullptr && i < axisCount; ++i) {
        ImGui::PushID(static_cast<int>(count + i));
        const char* direction = PADGetAxisDirectionLabel(axes[i].padAxis);
        const std::string label = std::string(PADGetAxisName(axes[i].padAxis)) + " " +
                                  (direction != nullptr ? direction : "");
        DrawKeyBinding(label.c_str(), axes[i].scancode, RebindKind::KeyboardAxis, axes[i].padAxis);
        ImGui::PopID();
    }
    ImGui::Unindent();
}

int ExpressionResizeCallback(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* text = static_cast<std::string*>(data->UserData);
        text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = text->data();
    }
    return 0;
}

void DrawExpressionSettings() {
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + Scaled(440.0f));
    ImGui::TextDisabled(
        "Optional. An expression overrides nothing: its result is combined with the "
        "button mapping above. Operators ! & | ^ and functions if, min, max, clamp, "
        "timer, toggle, hold, tap, pulse, smooth, deadzone behave as they do in Dolphin.");
    ImGui::PopTextWrapPos();

    static std::array<std::string, InputBindings::kControls.size()> errors;
    static std::array<std::string, InputBindings::kControls.size()> buffers;
    static std::string importStatus;
    static int loadedPort = -1;
    static bool reloadBuffers = true;
    const auto port = static_cast<uint32_t>(g_controllerPort);

    if (loadedPort != g_controllerPort || reloadBuffers) {
        for (size_t i = 0; i < buffers.size(); ++i) {
            buffers[i] = InputBindings::GetExpression(port, i);
        }
        errors.fill(std::string());
        loadedPort = g_controllerPort;
        reloadBuffers = false;
    }

    if (ImGui::Button("Import from Dolphin")) {
        const std::string path = InputBindings::DefaultDolphinConfigPath();
        std::string summary;
        std::string error;
        if (InputBindings::ImportDolphinConfig(path, g_controllerPort + 1, port, summary, error) < 0) {
            importStatus = error;
        } else {
            importStatus = summary;
            errors.fill(std::string());
            reloadBuffers = true;
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Reads [GCPad%d] from %%APPDATA%%\\Dolphin Emulator\\Config\\GCPadNew.ini,\n"
                          "or GCPadNew.ini next to the executable.", g_controllerPort + 1);
    }
    if (!importStatus.empty()) {
        ImGui::TextDisabled("%s", importStatus.c_str());
    }

    for (size_t i = 0; i < InputBindings::kControls.size(); ++i) {
        ImGui::PushID(static_cast<int>(i) + 2000);
        std::string& text = buffers[i];
        ImGui::SetNextItemWidth(Scaled(300.0f));
        if (ImGui::InputText(InputBindings::kControls[i].label, text.data(), text.capacity() + 1,
                             ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackResize,
                             ExpressionResizeCallback, &text)) {
            std::string error;
            errors[i] = InputBindings::SetExpression(port, i, text, error) ? std::string() : error;
        }
        if (InputBindings::IsActive(port, i)) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "active");
        }
        if (!errors[i].empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.3f, 1.0f), "%s", errors[i].c_str());
        }
        ImGui::PopID();
    }
}

void DrawRumbleSettings() {
    if (setup_menu::Toggle(Tr("Controller vibration"), &g_rumbleEnabled)) {
        PAD_HLE_SetRumbleEnabled(g_rumbleEnabled);
        RuntimeConfigFile::SetRumbleEnabled(g_rumbleEnabled);
        if (!g_rumbleEnabled) {
            // Stop whatever is already running: the game will not send another
            // motor command until its own state machine decides to.
            constexpr std::array<uint32_t, PAD_MAX_CONTROLLERS> stopAll{
                PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD,
            };
            PADControlAllMotors(stopAll.data());
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(Tr("Applies to every port."));
    }
    if (!g_rumbleEnabled) return;
    static int strength = RuntimeConfigFile::RumbleStrength();
    setup_menu::Slider(Tr("Strength on gamepads"), &strength, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        RuntimeConfigFile::SetRumbleStrength(strength);
        int count = 0; // a short sample of the new strength
        SDL_JoystickID* ids = SDL_GetGamepads(&count);
        const auto level = static_cast<Uint16>(strength * 0xFFFF / 100);
        for (int i = 0; ids != nullptr && i < count; ++i) {
            if (SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[i])) SDL_RumbleGamepad(pad, level, level, 300);
        }
        SDL_free(ids);
    }
    ImGui::TextDisabled(Tr("Only while you play with the gamepad. A real Wii Remote always vibrates the way it does on the Wii."));
}

const char* TrickDirectionLabel(MotionTrick::Direction direction) {
    switch (direction) {
    case MotionTrick::Direction::Up: return "up";
    case MotionTrick::Direction::Down: return "down";
    case MotionTrick::Direction::Left: return "left";
    case MotionTrick::Direction::Right: return "right";
    default: return "";
    }
}

void DrawMotionTrickSettings(uint32_t port) {
    const MotionTrick::PortStatus status = MotionTrick::Status(port);
    const bool hasMotion = MotionTrick::PortHasMotion(port) && !status.sensorsUnavailable;
    bool enabled = MotionTrick::Enabled();
    ImGui::BeginDisabled(!hasMotion && !enabled);
    if (ImGui::Checkbox("Shake to trick", &enabled)) {
        MotionTrick::SetEnabled(enabled);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip(hasMotion
            ? "Flick the controller to trick off ramps, or to wheelie on a bike, like shaking a Wii Remote.\n"
              "The flick direction picks the trick. The D-pad keeps working. Applies to every player."
            : "Steam Input can hide a controller's motion sensor; turn it off for this game to use it here.");
    }
    if (!hasMotion) {
        ImGui::SameLine();
        ImGui::TextDisabled("(no motion sensor)");
        return;
    }
    if (!enabled) {
        return;
    }

    ImGui::Indent();
    int sensitivity = MotionTrick::Sensitivity();
    ImGui::SetNextItemWidth(Scaled(160.0f));
    if (ImGui::SliderInt("Sensitivity##motion", &sensitivity, MotionTrick::kMinSensitivity,
                         MotionTrick::kMaxSensitivity, "%d", ImGuiSliderFlags_AlwaysClamp)) {
        MotionTrick::SetSensitivity(sensitivity);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Higher reacts to smaller flicks. Lower it if you trick or wheelie by accident while steering.");
    }

    constexpr float kMeterScale = 1.5f;
    const ImVec2 meterPos = ImGui::GetCursorScreenPos();
    const ImVec2 meterSize(Scaled(160.0f), ImGui::GetFrameHeight() * 0.6f);
    ImGui::ProgressBar(std::min(status.intensity / kMeterScale, 1.0f), meterSize, "");
    const float thresholdX = meterPos.x + meterSize.x / kMeterScale;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(thresholdX, meterPos.y), ImVec2(thresholdX, meterPos.y + meterSize.y),
                                        ImGui::GetColorU32(ImGuiCol_Text), 2.0f);
    ImGui::SameLine();
    const bool recent = status.lastTrick != MotionTrick::Direction::None &&
                        MotionTrick::NowUs() - status.lastTrickUs < 700'000;
    if (recent) {
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "Trick! (%s)", TrickDirectionLabel(status.lastTrick));
    } else {
        ImGui::TextDisabled("Flick to test");
    }
    ImGui::Unindent();
}

void DrawGamepadMapping(uint32_t port) {
    uint32_t mappingCount = 0;
    PADButtonMapping* mappings = PADGetButtonMappings(port, &mappingCount);
    if (mappings == nullptr || mappingCount != PAD_BUTTON_COUNT) {
        return;
    }

    uint32_t altMappingCount = 0;
    PADButtonMapping* altMappings = PADGetAltButtonMappings(port, &altMappingCount);

    const auto writeBinding = [port](size_t index, uint32_t primaryNative, uint32_t altNative) {
        std::string value = NativeBindingConfig(primaryNative);
        if (altNative != PAD_NATIVE_BUTTON_INVALID) {
            value += ',';
            value += NativeBindingConfig(altNative);
        }
        RuntimeConfigFile::SetPortControllerButton(port, index, value);
    };

    // Which rows show the second-binding button without one being bound yet;
    // reset when the user switches ports so a stale "+" click doesn't linger.
    static std::array<bool, PAD_BUTTON_COUNT> altRowExpanded{};
    static int altRowExpandedPort = -1;
    if (altRowExpandedPort != static_cast<int>(port)) {
        altRowExpandedPort = static_cast<int>(port);
        altRowExpanded.fill(false);
    }

    ImGui::TextUnformatted("Layout:");
    ImGui::SameLine();
    if (ImGui::SmallButton("GameCube")) {
        PADRestoreDefaultMapping(port);
        uint32_t restoredCount = 0;
        if (PADButtonMapping* restored = PADGetButtonMappings(port, &restoredCount)) {
            for (size_t i = 0; i < kControllerButtons.size(); ++i) {
                const auto it = std::find_if(restored, restored + restoredCount, [&](const PADButtonMapping& mapping) {
                    return mapping.padButton == kControllerButtons[i].padButton;
                });
                if (it != restored + restoredCount) {
                    RuntimeConfigFile::SetPortControllerButton(port, i, NativeButtonForValue(it->nativeButton).configName);
                }
            }
        }
        altRowExpanded.fill(false);
        PADSerializeMappings();
        mappings = PADGetButtonMappings(port, &mappingCount);
    }
    const auto applyPreset = [&](const std::array<const char*, PAD_BUTTON_COUNT>& preset) {
        for (size_t i = 0; i < kControllerButtons.size(); ++i) {
            if (const NativeButtonItem* native = FindNativeButton(preset[i])) {
                PADSetButtonMapping(port, PADButtonMapping{native->nativeButton, kControllerButtons[i].padButton});
                PADSetAltButtonMapping(port,
                                       PADButtonMapping{PAD_NATIVE_BUTTON_INVALID, kControllerButtons[i].padButton});
                RuntimeConfigFile::SetPortControllerButton(port, i, preset[i]);
            }
        }
        altRowExpanded.fill(false);
        PADSerializeMappings();
        mappings = PADGetButtonMappings(port, &mappingCount);
    };
    ImGui::SameLine();
    if (ImGui::SmallButton("Classic Controller Pro")) {
        applyPreset(kClassicProPreset);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("PlayStation")) {
        applyPreset(kPlayStationPreset);
    }

    ImGui::TextDisabled("Click a binding, then press the input to use. Triggers: LT/L2, RT/R2.");
    ImGui::TextDisabled("Bindings are saved for this port; ports never rebound use the shared mapping.");
    const float bindingWidth = ImGui::CalcTextSize("Right shoulder (RB / R1)").x +
                               ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f;
    const float bindingX = ImGui::GetCursorPosX() + ImGui::CalcTextSize("D-pad Right").x +
                           ImGui::GetStyle().ItemSpacing.x * 2.0f;
    for (size_t i = 0; i < kControllerButtons.size(); ++i) {
        auto mappingIt = std::find_if(mappings, mappings + mappingCount, [&](const PADButtonMapping& mapping) {
            return mapping.padButton == kControllerButtons[i].padButton;
        });
        if (mappingIt == mappings + mappingCount) {
            continue;
        }
        PADButtonMapping* altIt = nullptr;
        if (altMappings != nullptr && altMappingCount == PAD_BUTTON_COUNT) {
            const auto it = std::find_if(altMappings, altMappings + altMappingCount, [&](const PADButtonMapping& mapping) {
                return mapping.padButton == kControllerButtons[i].padButton;
            });
            if (it != altMappings + altMappingCount) {
                altIt = it;
            }
        }

        const NativeButtonItem& current = NativeButtonForValue(mappingIt->nativeButton);
        ImGui::PushID(static_cast<int>(i));
        const auto drawThreshold = [&](PADButtonMapping* mapping, bool secondary) {
            if (!PADIsAxisButton(mapping->nativeButton)) return;
            int threshold = static_cast<int>(PADAxisButtonThreshold(mapping->nativeButton));
            ImGui::SetNextItemWidth(bindingWidth);
            if (ImGui::SliderInt(secondary ? "##altThreshold" : "##primaryThreshold", &threshold,
                                 1, 100, "Threshold: %d%%", ImGuiSliderFlags_AlwaysClamp)) {
                const PADButtonMapping updated = {
                    PADAxisButtonIdentity(mapping->nativeButton) | (static_cast<uint32_t>(threshold) << 8),
                    mapping->padButton,
                };
                if (secondary) PADSetAltButtonMapping(port, updated);
                else PADSetButtonMapping(port, updated);
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                writeBinding(i, mappingIt->nativeButton,
                             altIt != nullptr ? altIt->nativeButton : PAD_NATIVE_BUTTON_INVALID);
                PADSerializeMappings();
            }
        };
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(kControllerButtons[i].label);
        ImGui::SameLine(bindingX);
        ImGui::BeginGroup();
        const std::string primaryCaption = std::string(current.label) + "##primary";
        if (ImGui::Button(primaryCaption.c_str(), ImVec2(bindingWidth, 0.0f))) {
            BeginRebind(RebindKind::Controller, kControllerButtons[i].padButton, kControllerButtons[i].label);
        }
        drawThreshold(mappingIt, false);
        ImGui::EndGroup();
        if (altIt != nullptr) {
            const bool altBound = altIt->nativeButton != PAD_NATIVE_BUTTON_INVALID;
            if (!altBound && !altRowExpanded[i]) {
                ImGui::SameLine();
                if (ImGui::SmallButton("+")) {
                    altRowExpanded[i] = true;
                    BeginRebind(RebindKind::Controller, kControllerButtons[i].padButton, kControllerButtons[i].label, true);
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Add a second binding; pressing either one works");
                }
            } else {
                ImGui::SameLine();
                ImGui::TextUnformatted("or");
                ImGui::SameLine();
                ImGui::BeginGroup();
                const char* altLabel = altBound ? NativeButtonForValue(altIt->nativeButton).label : "None";
                const std::string altCaption = std::string(altLabel) + "##alt";
                if (ImGui::Button(altCaption.c_str(), ImVec2(bindingWidth, 0.0f))) {
                    BeginRebind(RebindKind::Controller, kControllerButtons[i].padButton, kControllerButtons[i].label, true);
                }
                drawThreshold(altIt, true);
                ImGui::EndGroup();
            }
        }
        ImGui::PopID();
    }
}

std::string ControllerLabel(uint32_t index) {
    const char* name = PADGetNameForControllerIndex(index);
    return name != nullptr ? name : "Unknown controller";
}

// One row per player: the device combo replaces separate assign/unassign/keyboard controls.
void DrawPlayerRow(uint32_t port) {
    const bool keyboard = KeyboardActive(port);
    const int32_t assigned = PADGetIndexForPort(port);
    std::string preview = "None";
    if (keyboard) {
        preview = "Keyboard and mouse";
    } else if (assigned >= 0) {
        preview = ControllerLabel(static_cast<uint32_t>(assigned));
    } else if (const Wiimote::SlotInfo remote = Wiimote::Slot(port); remote.attached) {
        preview = WiiRemoteLabel(remote);
    }

    ImGui::PushID(static_cast<int>(port));
    const std::string label = "Player " + std::to_string(port + 1);
    ImGui::AlignTextToFramePadding();
    if (ImGui::RadioButton(label.c_str(), g_controllerPort == static_cast<int>(port))) {
        g_controllerPort = static_cast<int>(port);
    }
    ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + ImGui::CalcTextSize("Player 0").x + ImGui::GetFrameHeight() + Scaled(16.0f));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##device", preview.c_str())) {
        g_controllerPort = static_cast<int>(port);
        if (ImGui::Selectable("None", !keyboard && assigned < 0)) {
            SetKeyboardActive(port, false);
            PADClearPort(port);
            g_configuredControllerIndices.fill(std::numeric_limits<int32_t>::min());
        }
        const uint32_t controllerCount = PADCount();
        for (uint32_t index = 0; index < controllerCount; ++index) {
            std::string item = ControllerLabel(index);
            for (uint32_t other = 0; other < PAD_MAX_CONTROLLERS; ++other) {
                if (other != port && PADGetIndexForPort(other) == static_cast<s32>(index)) {
                    item += " (Player " + std::to_string(other + 1) + ")";
                    break;
                }
            }
            ImGui::PushID(static_cast<int>(index));
            if (ImGui::Selectable(item.c_str(), !keyboard && assigned == static_cast<int32_t>(index))) {
                SetKeyboardActive(port, false);
                PADSetPortForIndex(index, port);
                g_configuredControllerIndices.fill(std::numeric_limits<int32_t>::min());
                ApplyConfiguredMappings();
            }
            ImGui::PopID();
        }
        if (ImGui::Selectable("Keyboard and mouse", keyboard)) {
            SetKeyboardActive(port, true);
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
}

void DrawAudioSettings() {
    setup_menu::Section(Tr("Volume"));
    if (setup_menu::Slider(Tr("Master"), &g_audioVolumePercent, 0, 100, "%d%%")) {
        const float volume = static_cast<float>(g_audioVolumePercent) / 100.0f;
        AudioBackend::Instance().SetMasterVolume(volume);
        RuntimeConfigFile::SetAudioVolume(volume);
    }
    if (setup_menu::Slider(Tr("Music"), &g_musicVolumePercent, 0, 100, "%d%%")) {
        const float volume = static_cast<float>(g_musicVolumePercent) / 100.0f;
        MusicAttenuation::SetMusicVolume(volume);
        RuntimeConfigFile::SetMusicVolume(volume);
    }
    if (setup_menu::Slider(Tr("Sound Effects"), &g_soundEffectsVolumePercent, 0, 100, "%d%%")) {
        const float volume = static_cast<float>(g_soundEffectsVolumePercent) / 100.0f;
        MusicAttenuation::SetSoundEffectsVolume(volume);
        RuntimeConfigFile::SetSoundEffectsVolume(volume);
    }
    if (setup_menu::Slider(Tr("UI"), &g_uiVolumePercent, 0, 100, "%d%%")) {
        const float volume = static_cast<float>(g_uiVolumePercent) / 100.0f;
        MusicAttenuation::SetUiVolume(volume);
        RuntimeConfigFile::SetUiVolume(volume);
    }
    if (setup_menu::Slider(Tr("Voices"), &g_voicesVolumePercent, 0, 100, "%d%%")) {
        const float volume = static_cast<float>(g_voicesVolumePercent) / 100.0f;
        MusicAttenuation::SetVoicesVolume(volume);
        RuntimeConfigFile::SetVoicesVolume(volume);
    }
    if (setup_menu::Slider(Tr("Wii Remote speaker"), &g_remoteSpeakerPercent, 0, 100, "%d%%")) {
        RuntimeConfigFile::SetRemoteSpeakerVolume(static_cast<float>(g_remoteSpeakerPercent) / 100.0f);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(Tr("Sounds the game plays through the Wii Remote. With a real remote connected they come from it."));
    }
    if (setup_menu::Toggle(Tr("Mute"), &g_audioMuted)) {
        AudioBackend::Instance().SetMuted(g_audioMuted);
        RuntimeConfigFile::SetAudioMuted(g_audioMuted);
    }
    if (setup_menu::Button(Tr("Mute shortcut"), KeyBindingName(g_muteHotkey))) BeginRebind(RebindKind::MuteHotkey, 0, Tr("Mute shortcut"));
    setup_menu::Section(Tr("Playback"));
    if (setup_menu::Toggle(Tr("Mix audio on a worker thread"), &g_audioMixWorker)) {
        // Applies immediately: SetMixWorkerEnabled joins any in-flight mix
        // before switching, so the change never lands mid-frame.
        AxDspHle::SetMixWorkerEnabled(g_audioMixWorker);
        RuntimeConfigFile::SetAudioMixWorker(g_audioMixWorker);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            Tr("Runs the AX/DSP voice mix off the game thread. Turn this off if you "
            "suspect an audio problem; the mix then runs inline as it used to."));
    }
    if (setup_menu::Toggle(Tr("Mute game music while external media is playing"),
                        &g_attenuateMusicWhenMediaPlays)) {
        MusicAttenuation::SetEnabled(g_attenuateMusicWhenMediaPlays);
        RuntimeConfigFile::SetAttenuateMusicWhenMediaPlays(g_attenuateMusicWhenMediaPlays);
    }
#if defined(__APPLE__)
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            Tr("Detects other apps with active audio output on macOS 14.2 or later. "
            "Apps that keep an output stream running silently may keep game music muted."));
    }
#endif
    if (g_attenuateMusicWhenMediaPlays) {
        if (MusicAttenuation::IsExternalMediaPlaying()) {
            ImGui::TextDisabled(Tr("External media is playing; game music is muted."));
        } else if (!MusicAttenuation::IsMediaControlInitializationComplete()) {
            ImGui::TextDisabled(Tr("Checking external audio..."));
        } else if (!MusicAttenuation::IsMediaControlAvailable()) {
#if defined(__APPLE__)
            ImGui::TextDisabled(Tr("External audio detection unavailable (requires macOS 14.2 or later)."));
#else
            ImGui::TextDisabled(Tr("Media controls are unavailable."));
#endif
        } else {
            ImGui::TextDisabled(Tr("No external media is currently playing."));
        }
    }
}

// "21:9" for the names on the box, otherwise the plain ratio.
std::string ScreenShape(ImVec2 size) {
    const float ratio = size.y > 0 ? size.x / size.y : 0;
    constexpr std::pair<float, const char*> kNames[]{{4.0f / 3, "4:3"}, {1.6f, "16:10"}, {16.0f / 9, "16:9"}, {2.37f, "21:9"}, {32.0f / 9, "32:9"}};
    for (const auto& [value, name] : kNames) {
        if (std::fabs(ratio - value) < value * 0.025f) return name;
    }
    char text[16];
    std::snprintf(text, sizeof(text), "%.2f:1", ratio);
    return text;
}

void DrawGraphicsSettings() {
    setup_menu::Section(Tr("Screen"));
    g_displayMode = static_cast<int>(aurora_get_display_mode());
    static const bool wideAtLaunch = g_widescreen;
    enum { kWholeScreen, kOriginalWide, kOriginalNarrow };
    const int shape = !g_widescreen ? kOriginalNarrow : g_forceAspect ? kOriginalWide : kWholeScreen;
    const std::string wholeScreen = std::string(Tr("Like the screen")) + " (" + ScreenShape(ImGui::GetIO().DisplaySize) + ")";
    const std::array<std::string, 3> shapes{wholeScreen, "16:9", "4:3"};
    if (setup_menu::BeginChoice(Tr("Aspect ratio"), shapes[static_cast<size_t>(shape)].c_str())) {
        for (int i = 0; i < static_cast<int>(shapes.size()); ++i) {
            if (!ImGui::Selectable(shapes[static_cast<size_t>(i)].c_str(), i == shape) || i == shape) continue;
            g_widescreen = i != kOriginalNarrow;
            g_forceAspect = i != kWholeScreen;
            RuntimeConfigFile::SetWidescreen(g_widescreen);
            RuntimeConfigFile::SetForceAspect(g_forceAspect);
            // The game asks for 4:3 or 16:9 only once, when it starts.
            if (g_widescreen == wideAtLaunch) SetMkwForceAspect(g_forceAspect);
        }
        ImGui::EndCombo();
    }
    if (g_widescreen != wideAtLaunch) ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), Tr("Restart the game to apply this change."));
    ImGui::TextDisabled(Tr("Like the screen: 21:9, 32:9 or 16:10 without bars or distortion. 16:9 and 4:3 add black bars where the screen has another shape."));
    const bool fillScreen = g_widescreen && !g_forceAspect;
    if (fillScreen) {
        if (setup_menu::Slider(Tr("Displays towards the edge"), &g_displaysToEdge, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
            WideScreen::SetDisplaysToEdge(g_displaysToEdge);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) RuntimeConfigFile::SetDisplaysToEdge(g_displaysToEdge);
        ImGui::TextDisabled("%s", Tr("Map, energy and points on wide screens. 0%: as far in as on a 16:9 screen."));
        if (setup_menu::Toggle(Tr("Cutscenes in the original format"), &g_originalCutscenes)) {
            SetOriginalCutscenes(g_originalCutscenes);
            RuntimeConfigFile::SetOriginalCutscenes(g_originalCutscenes);
        }
        ImGui::TextDisabled(Tr("Scenes in game graphics get black bars at the sides, as they were made. Videos always keep their format."));
    }
    if (ChoiceCombo(Tr("Display mode"), &g_displayMode, {"Windowed", "Borderless fullscreen", "Exclusive fullscreen"})) {
        const auto mode = static_cast<AuroraDisplayMode>(g_displayMode);
        aurora_set_display_mode(mode);
        const AuroraDisplayMode activeMode = aurora_get_display_mode();
        if (activeMode == mode) {
            RuntimeConfigFile::SetDisplayMode(std::string(kDisplayModeConfigNames[static_cast<size_t>(g_displayMode)]));
        } else {
            g_displayMode = static_cast<int>(activeMode);
        }
    }
    if (g_displayMode == AURORA_DISPLAY_MODE_EXCLUSIVE) {
        ImGui::TextDisabled(
            Tr("Requests the closest native-resolution display mode to the output frame "
            "rate (60 Hz, or the frame interpolation target)."));
    }
#if defined(__APPLE__)
    const bool metalFxSupported = aurora_is_metalfx_spatial_supported();
    ImGui::BeginDisabled(!metalFxSupported);
    if (setup_menu::Toggle(Tr("MetalFX spatial upscaling"), &g_metalFxSpatialUpscaling)) {
        aurora_set_metalfx_spatial(g_metalFxSpatialUpscaling);
        RuntimeConfigFile::SetMetalFxSpatialUpscaling(g_metalFxSpatialUpscaling);
    }
    ImGui::EndDisabled();
    switch (aurora_get_metalfx_status()) {
    case AURORA_METALFX_ACTIVE:
        ImGui::TextDisabled(Tr("Active: upscaling the game image before the overlay."));
        break;
    case AURORA_METALFX_NOT_UPSCALING:
        ImGui::TextDisabled(Tr("Choose a lower internal resolution to use MetalFX."));
        break;
    case AURORA_METALFX_UNSUPPORTED:
        ImGui::TextDisabled(Tr("Requires macOS 13+, Metal, and a MetalFX-capable GPU."));
        break;
    case AURORA_METALFX_ERROR:
        ImGui::TextDisabled(Tr("Unavailable after a renderer error; toggle off and on to retry."));
        break;
    case AURORA_METALFX_DISABLED:
        if (metalFxSupported) {
            ImGui::TextDisabled(Tr("Render below output resolution for sharper lower-cost output."));
        } else {
            ImGui::TextDisabled(Tr("MetalFX spatial upscaling is unavailable on this device."));
        }
        break;
    }
#endif
}

namespace debug_overlay {

constexpr float kGraphWindowMs = 2000.0f;
constexpr float kGameFrameMs = 1000.0f / 60.0f;
constexpr ImVec2 kGraphSize{420.0f, 90.0f};
constexpr ImU32 kNativeColor = IM_COL32(235, 235, 235, 255);
constexpr ImU32 kInterpolatedColor = IM_COL32(90, 200, 120, 255);
constexpr ImU32 kMissedColor = IM_COL32(255, 80, 80, 255);
constexpr ImU32 kLateColor = IM_COL32(255, 220, 60, 255);
// A present this far past its scheduled slot is visibly mistimed.
constexpr float kLatePresentMs = 1.0f;
constexpr ImU32 kBusyColor = IM_COL32(255, 170, 60, 220);
constexpr ImU32 kWaitColor = IM_COL32(110, 160, 255, 200);
constexpr ImVec4 kHeaderColor{0.55f, 0.8f, 1.0f, 1.0f};
constexpr ImVec4 kWarnColor{1.0f, 0.75f, 0.25f, 1.0f};

struct StepSample {
    float ms = 0.0f;     // duration, also the plotted height
    float overlay = -1;  // optional second series (negative: none)
    ImU32 color = kNativeColor;
};

// Time-axis step plot: every sample is as wide as it lasted, so a hitch reads as a wide, tall
// step and graphs sharing kGraphWindowMs line up in time. Newest sample is at the right edge.
void DrawStepGraph(const char* id, const StepSample* samples, size_t count, float yMaxMs,
                   std::initializer_list<std::pair<float, const char*>> references, ImU32 overlayColor) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 end{origin.x + kGraphSize.x, origin.y + kGraphSize.y};
    ImGui::Dummy(kGraphSize);
    ImGui::PushID(id);
    draw->AddRectFilled(origin, end, IM_COL32(0, 0, 0, 110));
    const auto yOf = [&](float ms) {
        return end.y - std::clamp(ms / yMaxMs, 0.0f, 1.0f) * kGraphSize.y;
    };
    for (const auto& [ms, label] : references) {
        if (ms <= 0.0f || ms > yMaxMs) {
            continue;
        }
        const float y = yOf(ms);
        draw->AddLine(ImVec2(origin.x, y), ImVec2(end.x, y), IM_COL32(255, 255, 255, 60));
        draw->AddText(ImVec2(origin.x + 2.0f, y - ImGui::GetTextLineHeight()), IM_COL32(255, 255, 255, 120), label);
    }
    char top[32];
    std::snprintf(top, sizeof(top), "%.0f ms", yMaxMs);
    draw->AddText(ImVec2(end.x - ImGui::CalcTextSize(top).x - 2.0f, origin.y), IM_COL32(255, 255, 255, 120), top);

    const float pixelsPerMs = kGraphSize.x / kGraphWindowMs;
    float right = end.x;
    float previousY = -1.0f;
    float previousOverlayY = -1.0f;
    for (size_t i = count; i-- > 0 && right > origin.x;) {
        const StepSample& sample = samples[i];
        const float left = std::max(origin.x, right - sample.ms * pixelsPerMs);
        const float y = yOf(sample.ms);
        draw->AddLine(ImVec2(left, y), ImVec2(right, y), sample.color, 1.5f);
        if (previousY >= 0.0f) {
            draw->AddLine(ImVec2(right, y), ImVec2(right, previousY), sample.color, 1.0f);
        }
        previousY = y;
        if (sample.overlay >= 0.0f) {
            const float overlayY = yOf(sample.overlay);
            draw->AddLine(ImVec2(left, overlayY), ImVec2(right, overlayY), overlayColor, 1.0f);
            if (previousOverlayY >= 0.0f) {
                draw->AddLine(ImVec2(right, overlayY), ImVec2(right, previousOverlayY), overlayColor, 1.0f);
            }
            previousOverlayY = overlayY;
        }
        right = left;
    }
    ImGui::PopID();
}

// Events per second over the time the counted samples actually cover; a long hitch can make that
// more than the nominal one-second window.
float PerSecond(size_t count, float coveredMs) {
    return coveredMs > 0.0f ? static_cast<float>(count) * 1000.0f / coveredMs : 0.0f;
}

// Y range that keeps the expected frame time in the lower half and still shows spikes.
float GraphRange(float expectedMs, float worstMs) {
    float range = std::max(expectedMs * 2.0f, 8.0f);
    while (range < worstMs && range < 100.0f) {
        range *= 2.0f;
    }
    return range;
}

struct WindowStats {
    float fps = 0.0f;
    float onePercentLowFps = 0.0f;
    float worstMs = 0.0f;
    size_t count = 0;
};

// Stats over the newest samples covering `windowMs`.
template <typename T, typename F>
WindowStats ComputeStats(const T* samples, size_t count, float windowMs, F&& durationOf) {
    WindowStats stats;
    std::vector<float> durations;
    float total = 0.0f;
    for (size_t i = count; i-- > 0 && total < windowMs;) {
        const float ms = durationOf(samples[i]);
        if (ms <= 0.0f) {
            continue;
        }
        durations.push_back(ms);
        total += ms;
    }
    if (durations.empty() || total <= 0.0f) {
        return stats;
    }
    stats.count = durations.size();
    stats.fps = 1000.0f * static_cast<float>(durations.size()) / total;
    const size_t p99 = std::min(durations.size() - 1, durations.size() * 99 / 100);
    std::nth_element(durations.begin(), durations.begin() + static_cast<ptrdiff_t>(p99), durations.end());
    stats.onePercentLowFps = durations[p99] > 0.0f ? 1000.0f / durations[p99] : 0.0f;
    stats.worstMs = *std::max_element(durations.begin(), durations.end());
    return stats;
}

// Interpolation counters are cumulative; the overlay shows them as per-second rates.
struct InterpolationRates {
    Clock::time_point sampledAt{};
    AuroraFrameInterpolationDiagnostics last{};
    uint64_t lastSkippedSlots = 0;
    float sealedPerSecond = 0.0f;
    float lowMatchPercent = 0.0f;
    float replayUnsafePercent = 0.0f;
    float slotReductionsPerSecond = 0.0f;
    float lateSealDropsPerSecond = 0.0f;
    float skippedSlotsPerSecond = 0.0f;
};
InterpolationRates g_interpolationRates;

std::array<float, PerfStats::kFrameHistorySize> g_matchHistory{};
size_t g_matchHistoryWrite = 0;
uint64_t g_matchSampledFrame = UINT64_MAX;

void UpdateInterpolationRates(const AuroraFrameInterpolationDiagnostics& now) {
    InterpolationRates& rates = g_interpolationRates;
    const auto time = Clock::now();
    const uint64_t skipped = aurora_get_skipped_interpolation_slots();
    if (rates.sampledAt == Clock::time_point{} || now.framesSealed < rates.last.framesSealed) {
        rates.sampledAt = time;
        rates.last = now;
        rates.lastSkippedSlots = skipped;
        return;
    }
    const float seconds = std::chrono::duration<float>(time - rates.sampledAt).count();
    if (seconds < 1.0f) {
        return;
    }
    const auto delta = [](uint64_t current, uint64_t previous) {
        return static_cast<float>(current >= previous ? current - previous : 0);
    };
    const float sealed = delta(now.framesSealed, rates.last.framesSealed);
    rates.sealedPerSecond = sealed / seconds;
    rates.lowMatchPercent = sealed > 0 ? 100.0f * delta(now.framesLowMatch, rates.last.framesLowMatch) / sealed : 0;
    rates.replayUnsafePercent =
        sealed > 0 ? 100.0f * delta(now.framesReplayUnsafe, rates.last.framesReplayUnsafe) / sealed : 0;
    rates.slotReductionsPerSecond = delta(now.slotReductions, rates.last.slotReductions) / seconds;
    rates.lateSealDropsPerSecond = delta(now.lateSealDrops, rates.last.lateSealDrops) / seconds;
    rates.skippedSlotsPerSecond = delta(skipped, rates.lastSkippedSlots) / seconds;
    rates.sampledAt = time;
    rates.last = now;
    rates.lastSkippedSlots = skipped;
}

void SectionHeader(const char* text) {
    ImGui::Spacing();
    ImGui::TextColored(kHeaderColor, "%s", text);
}

void Legend(ImU32 color, const char* label) {
    ImGui::SameLine();
    ImGui::ColorButton(label, ImGui::ColorConvertU32ToFloat4(color),
                       ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoBorder,
                       ImVec2(ImGui::GetTextLineHeight() * 0.6f, ImGui::GetTextLineHeight() * 0.6f));
    ImGui::SameLine(0.0f, 3.0f);
    ImGui::TextDisabled("%s", label);
}

void DrawPresentSection(uint32_t targetFps) {
    static std::array<AuroraPresentSample, 1024> history{};
    const uint32_t count = aurora_get_present_history(history.data(), static_cast<uint32_t>(history.size()));
    const WindowStats stats =
        ComputeStats(history.data(), count, 1000.0f, [](const AuroraPresentSample& s) { return s.intervalMs; });

    std::vector<StepSample> steps;
    steps.reserve(count);
    float interpolatedMs = 0.0f;
    float totalMs = 0.0f;
    float waitTotal = 0.0f;
    float waitWorst = 0.0f;
    size_t waitCount = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const auto& sample = history[i];
        if (sample.intervalMs <= 0.0f) {
            continue;
        }
        steps.push_back({.ms = sample.intervalMs,
                         .overlay = sample.waitMs,
                         .color = sample.lateMs > kLatePresentMs ? kLateColor
                                  : sample.interpolated          ? kInterpolatedColor
                                                                 : kNativeColor});
    }
    float covered = 0.0f;
    size_t latePresents = 0;
    for (uint32_t i = count; i-- > 0 && covered < 1000.0f;) {
        const auto& sample = history[i];
        covered += sample.intervalMs;
        totalMs += sample.intervalMs;
        if (sample.interpolated) {
            interpolatedMs += sample.intervalMs;
        }
        waitTotal += sample.waitMs;
        waitWorst = std::max(waitWorst, sample.waitMs);
        latePresents += sample.lateMs > kLatePresentMs ? 1 : 0;
        ++waitCount;
    }

    SectionHeader("Presented frames (every frame sent to the display)");
    if (stats.count == 0) {
        ImGui::TextDisabled("No presents yet");
        return;
    }
    ImGui::Text("%.1f fps   1%% low %.1f   worst %.2f ms", stats.fps, stats.onePercentLowFps, stats.worstMs);
    ImGui::Text("interpolated %.0f%% of screen time   present wait avg %.2f / max %.2f ms",
                totalMs > 0 ? 100.0f * interpolatedMs / totalMs : 0.0f,
                waitCount ? waitTotal / static_cast<float>(waitCount) : 0.0f, waitWorst);
    if (latePresents > 0) {
        ImGui::TextColored(kWarnColor, "late presents %.1f/s: shown more than %.0f ms after their slot",
                           PerSecond(latePresents, covered), kLatePresentMs);
    }
    const float expectedMs = targetFps > 60 ? 1000.0f / static_cast<float>(targetFps) : kGameFrameMs;
    char targetLabel[32];
    std::snprintf(targetLabel, sizeof(targetLabel), "%u fps", targetFps > 60 ? targetFps : 60u);
    DrawStepGraph("presents", steps.data(), steps.size(), GraphRange(expectedMs, stats.worstMs),
                  {{expectedMs, targetLabel}, {kGameFrameMs, "60 fps"}}, kWaitColor);
    ImGui::TextDisabled("Legend:");
    Legend(kNativeColor, "native");
    Legend(kInterpolatedColor, "interpolated");
    Legend(kLateColor, "late");
    Legend(kWaitColor, "present wait");
}

void DrawGameFrameSection() {
    std::array<PerfStats::FrameSample, PerfStats::kFrameHistorySize> history{};
    const size_t count = PerfStats::CopyFrameHistory(history.data(), history.size());
    SectionHeader("Game frames (60 Hz simulation + GX)");
    if (count == 0) {
        ImGui::TextDisabled("Collecting...");
        return;
    }
    const WindowStats stats = ComputeStats(history.data(), count, 1000.0f,
                                           [](const PerfStats::FrameSample& s) { return s.intervalMs; });
    std::vector<StepSample> steps;
    steps.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        steps.push_back({.ms = history[i].intervalMs,
                         .overlay = history[i].busyMs,
                         .color = history[i].missedRetrace ? kMissedColor : kNativeColor});
    }
    float busyTotal = 0.0f;
    float busyWorst = 0.0f;
    size_t busyCount = 0;
    size_t missed = 0;
    float covered = 0.0f;
    for (size_t i = count; i-- > 0 && covered < 1000.0f;) {
        covered += history[i].intervalMs;
        busyTotal += history[i].busyMs;
        busyWorst = std::max(busyWorst, history[i].busyMs);
        missed += history[i].missedRetrace ? 1 : 0;
        ++busyCount;
    }
    const float busyAverage = busyCount ? busyTotal / static_cast<float>(busyCount) : 0.0f;
    ImGui::Text("%.1f fps   1%% low %.1f   worst %.2f ms", stats.fps, stats.onePercentLowFps, stats.worstMs);
    if (missed > 0) {
        ImGui::TextColored(kWarnColor, "missed vblank %.1f/s: those frames lose their interpolated slots",
                           PerSecond(missed, covered));
    }
    ImGui::Text("game thread busy avg %.2f / max %.2f ms (budget %.2f ms, %.0f%% used)", busyAverage, busyWorst,
                kGameFrameMs, 100.0f * busyAverage / kGameFrameMs);
    DrawStepGraph("game", steps.data(), steps.size(), GraphRange(kGameFrameMs, stats.worstMs),
                  {{kGameFrameMs, "16.7 ms"}}, kBusyColor);
    ImGui::TextDisabled("Legend:");
    Legend(kNativeColor, "frame time");
    Legend(kMissedColor, "missed vblank");
    Legend(kBusyColor, "game thread busy");
}

void DrawInterpolationSection(uint32_t targetFps) {
    SectionHeader("Frame interpolation");
    AuroraFrameInterpolationDiagnostics diagnostics{};
    aurora_get_frame_interpolation_diagnostics(&diagnostics);
    UpdateInterpolationRates(diagnostics);
    if (targetFps <= 60 || diagnostics.targetFps == 0) {
        ImGui::TextDisabled("Off");
        return;
    }
    const float matchPercent =
        diagnostics.matchable ? 100.0f * static_cast<float>(diagnostics.matches) / diagnostics.matchable : 100.0f;
    if (g_matchSampledFrame != g_presentedFrame) {
        g_matchSampledFrame = g_presentedFrame;
        g_matchHistory[g_matchHistoryWrite] = matchPercent;
        g_matchHistoryWrite = (g_matchHistoryWrite + 1) % g_matchHistory.size();
    }
    const auto& rates = g_interpolationRates;
    ImGui::Text("target %u fps   slots %u/%u   %s%s", diagnostics.targetFps, diagnostics.activeSamples,
                diagnostics.targetSamples, diagnostics.eligible ? "active" : "inactive",
                diagnostics.replaySafe ? "" : ", replay unsafe");
    ImGui::Text("draws matched %.0f%% (%u/%u, %u candidates)", matchPercent, diagnostics.matches,
                diagnostics.matchable, diagnostics.candidates);
    // Matched but rejected by the motion gate: these repeat the end pose in every slot, which looks
    // like duplicated frames while every timing number stays healthy.
    ImGui::TextColored(diagnostics.frozen > 0 ? kWarnColor : ImGui::GetStyleColorVec4(ImGuiCol_Text),
                       "frozen transforms %u (moved %u, turned %u, bad %u)   camera-arc %u", diagnostics.frozen,
                       diagnostics.frozenMoved, diagnostics.frozenTurned,
                       diagnostics.frozen - std::min(diagnostics.frozen, diagnostics.frozenMoved + diagnostics.frozenTurned),
                       diagnostics.rotationCompensated);
    const ImVec4 lowColor = rates.lowMatchPercent > 10.0f ? kWarnColor : ImGui::GetStyleColorVec4(ImGuiCol_Text);
    ImGui::TextColored(lowColor, "low-match frames %.0f%%   replay-unsafe frames %.0f%%", rates.lowMatchPercent,
                       rates.replayUnsafePercent);
    const bool dropping =
        rates.skippedSlotsPerSecond > 0.5f || rates.lateSealDropsPerSecond > 0.5f || rates.slotReductionsPerSecond > 0.5f;
    ImGui::TextColored(dropping ? kWarnColor : ImGui::GetStyleColorVec4(ImGuiCol_Text),
                       "slots dropped %.0f/s   late seals %.0f/s   slot reductions %.0f/s", rates.skippedSlotsPerSecond,
                       rates.lateSealDropsPerSecond, rates.slotReductionsPerSecond);
    // Unmatched draws render their end-frame pose in every slot: low match means parts of the
    // scene move at 60 Hz even though presents run at the target rate.
    std::array<float, PerfStats::kFrameHistorySize> ordered{};
    for (size_t i = 0; i < ordered.size(); ++i) {
        ordered[i] = g_matchHistory[(g_matchHistoryWrite + i) % g_matchHistory.size()];
    }
    ImGui::PlotLines("##match", ordered.data(), static_cast<int>(ordered.size()), 0, "draws matched % (per game frame)",
                     0.0f, 100.0f, ImVec2(kGraphSize.x, 45.0f));
}

void DrawRendererSection(double refreshRate, bool vsync) {
    SectionHeader("Renderer");
    const AuroraStats* stats = aurora_get_stats();
    ImGui::Text("%s   display %.0f Hz   VSync %s", GraphicsApiDisplayName(), refreshRate, vsync ? "on" : "off");
    if (stats != nullptr) {
        ImGui::Text("%u draws (%u merged)   %u pipelines   %u compiling", stats->drawCallCount,
                    stats->mergedDrawCallCount, stats->createdPipelines, stats->queuedPipelines);
        ImGui::Text("upload/frame: vtx %.1f KB  idx %.1f KB  uni %.1f KB  tex %.1f KB", stats->lastVertSize / 1024.0f,
                    stats->lastIndexSize / 1024.0f, stats->lastUniformSize / 1024.0f,
                    stats->lastTextureUploadSize / 1024.0f);
    }
}

} // namespace debug_overlay

void DrawFpsOverlay(float menuHeight) {
    AuroraPresentTiming presentTiming{};
    aurora_get_present_timing(&presentTiming);
    if (g_presentedFrame % 64 == 0) ApplyPictureFps();
    const uint32_t targetFps = PictureFps();
    const double refreshRate = aurora_get_display_refresh_rate();
    const bool interpolationInactive = targetFps > 60 && !aurora_display_shows_interpolation();
    static PacingWarning warning;
    const bool unevenPacing = !StartupScreenVisible() &&
        warning.Visible(targetFps, refreshRate, g_vsync, interpolationInactive, Clock::now());
    PerfStats::SetOverlayEnabled(g_debugOverlay);
    const bool showFps = g_showFps || g_debugOverlay;
    if (!showFps && !unevenPacing && !interpolationInactive) {
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    constexpr float kMargin = 10.0f;
    const float top = menuHeight + kMargin;
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - kMargin, top), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.55f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_AlwaysAutoResize |
                                         ImGuiWindowFlags_NoDecoration |
                                         ImGuiWindowFlags_NoFocusOnAppearing |
                                         ImGuiWindowFlags_NoInputs |
                                         ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoNav |
                                         ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("FPS Overlay", nullptr, kFlags)) {
        if (showFps && presentTiming.sampleCount == 0) {
            ImGui::TextUnformatted("FPS: --");
        } else if (showFps) {
            // Present timing includes the additional frames produced by
            // interpolation, so this remains the actual displayed FPS.
            ImGui::Text("FPS: %.1f", presentTiming.framesPerSecond);
            // Replay-unsafe frames hold the presented cadence with duplicated
            // slots, so the counter alone reads 180 while the motion on screen
            // is 60 Hz. Surface the divergence instead of hiding it.
            if (presentTiming.effectiveFramesPerSecond <
                presentTiming.framesPerSecond * 0.95) {
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), "Motion: %.1f",
                                   presentTiming.effectiveFramesPerSecond);
            }
        }
        if (interpolationInactive) {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                               "%u FPS interpolation has no effect on a %.0f Hz display.", targetFps,
                               refreshRate);
        }
        if (unevenPacing) {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                               "%u FPS interpolation on a %.0f Hz display without VSync is not smooth.\n"
                               "Enable VSync for smooth motion.",
                               targetFps, refreshRate);
        }
        if (g_debugOverlay) {
            ImGui::SetWindowFontScale(0.9f);
            debug_overlay::DrawPresentSection(targetFps);
            debug_overlay::DrawGameFrameSection();
            debug_overlay::DrawInterpolationSection(targetFps);
            debug_overlay::DrawRendererSection(refreshRate, g_vsync);
            ImGui::SetWindowFontScale(1.0f);
        }
    }
    ImGui::End();
}

void DrawShaderCompilationStatus(float menuHeight) {
    const uint32_t queuedPipelines = aurora_get_queued_pipeline_count();
    if (queuedPipelines == 0) {
        return;
    }

    constexpr float kMargin = 10.0f;
    const float top = menuHeight + kMargin;
    ImGui::SetNextWindowPos(ImVec2(kMargin, top), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(7.0f, 4.0f));
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoDecoration |
                                        ImGuiWindowFlags_NoFocusOnAppearing |
                                        ImGuiWindowFlags_NoInputs |
                                        ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoNav |
                                        ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Shader Compilation Status", nullptr, kFlags)) {
        ImGui::SetWindowFontScale(0.85f);
        ImGui::Text(Tr("Compiling shaders: %u"), queuedPipelines);
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void DrawStartupScreen() {
    if (!StartupScreenVisible()) {
        return;
    }

    setup_menu::DrawStartScreen();
}

void UpdateBootShaderState() {
    if (g_bootShadersReady.load(std::memory_order_relaxed)) {
        return;
    }
    const auto now = Clock::now();
    if (g_bootShaderWaitStart == Clock::time_point{}) {
        g_bootShaderWaitStart = now;
    }
    const uint32_t queued = aurora_get_queued_pipeline_count();
    if (queued == 0 || now - g_bootShaderWaitStart > kBootShaderWaitLimit) {
        g_bootShadersReady.store(true, std::memory_order_release);
    }
}

void DrawExitPrompt() {
    const char* const kTitle = Tr("Exit");
    if (g_exitPromptOpen && !ImGui::IsPopupOpen(kTitle)) ImGui::OpenPopup(kTitle);
    CenterPrompt();
    if (!ImGui::BeginPopupModal(kTitle, &g_exitPromptOpen, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted(Tr("Quit the game?"));
    if (ImGui::Button(Tr("Exit"), ImVec2(Scaled(120.0f), 0.0f))) ExitForAuroraWindowClose();
    ImGui::SameLine();
    if (ImGui::Button(Tr("Cancel"), ImVec2(Scaled(120.0f), 0.0f))) g_exitPromptOpen = false;
    if (!g_exitPromptOpen) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void DrawRestartPrompt() {
    const char* const kTitle = Tr("Restart required");
    if (g_restartPromptOpen && !ImGui::IsPopupOpen(kTitle)) ImGui::OpenPopup(kTitle);
    CenterPrompt();
    if (!ImGui::BeginPopupModal(kTitle, &g_restartPromptOpen, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted(g_wiiRemotesEnabled ? Tr("Wii Remotes will be used after you restart the game.")
                                               : Tr("Wii Remotes will stop being used after you restart the game."));
    if (ImGui::Button(Tr("Exit now"), ImVec2(Scaled(140.0f), 0.0f))) ExitForAuroraWindowClose();
    ImGui::SameLine();
    if (ImGui::Button(Tr("Restart later"), ImVec2(Scaled(140.0f), 0.0f))) g_restartPromptOpen = false;
    if (!g_restartPromptOpen) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void ApplyPictureFilter() { present_filter::Set({g_smaa, g_fsr1, g_sharpness}); }

void DrawBindingButton(Controls::Device device, size_t action) {
    ImGui::PushID(static_cast<int>(action * 2 + (device == Controls::Device::Keyboard)));
    std::string text = Controls::Binding(device, action);
    if (text.empty()) text = "-";
    if (ImGui::Button((text + "##bind").c_str(), {-FLT_MIN, 0})) {
        g_bindingLabel = Tr(Controls::kActions[action].label);
        g_bindingDevice = device;
        g_bindingAction = action;
        ImGui::OpenPopup(Tr("Change control"));
        g_bindingDelay = 2; // the press that opened this must not be the answer
    }
    CenterPrompt();
    if (ImGui::BeginPopupModal(Tr("Change control"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const bool pad = device == Controls::Device::Gamepad;
        ImGui::TextUnformatted(g_bindingLabel.c_str());
        ImGui::TextUnformatted(pad ? Tr("Press a button or trigger on the gamepad.") : Tr("Press a key or a mouse button."));
        ImGui::TextUnformatted(pad ? Tr("Delete: no button. Escape: cancel.") : Tr("F10: cancel."));
        if (g_bindingDelay > 0 && !ImGui::IsAnyMouseDown() && !ImGui::IsKeyDown(ImGuiKey_Enter) && !ImGui::IsKeyDown(ImGuiKey_Space) &&
            !ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown) && --g_bindingDelay == 0) {
            Controls::StartCapture(device, action);
            g_bindingDeadline = Clock::now() + std::chrono::seconds(10);
        }
        if (pad && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
            Controls::CancelCapture();
            Controls::ClearBinding(device, action);
        }
        if (g_bindingDelay == 0 && (!Controls::Capturing() || Clock::now() > g_bindingDeadline)) {
            Controls::CancelCapture();
            g_bindingDelay = -1;
        }
        if (g_bindingDelay < 0 || (pad && ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
            Controls::CancelCapture();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

// MadWorld is played with Wii Remote and Nunchuk; these are the gamepad, keyboard and mouse that stand in for them.
void DrawControlSettings() {
    int layout = Controls::ModernLayout() ? 1 : 0;
    if (ChoiceCombo(Tr("Gamepad layout"), &layout, {"As shown in the game", "Modern"})) Controls::SetModernLayout(layout == 1);
    ImGui::TextDisabled(layout == 1 ? Tr("X attacks, A jumps. In menus A is OK and B goes back.")
                                    : Tr("A is the A button the game asks for, X jumps."));
    ImGui::TextDisabled(Tr("Left stick: move. Right stick: swing. Press both sticks: this menu."));
    int prompts = static_cast<int>(Prompts::Chosen());
    if (ChoiceCombo(Tr("Button symbols"), &prompts, {"Automatic", "Gamepad", "Keyboard and mouse", "Wii Remote"})) Prompts::Choose(static_cast<Prompts::Style>(prompts));
    ImGui::TextDisabled(Tr("What the game shows when it asks for a button. Automatic follows the device you use."));
    bool mouse = Controls::MouseEnabled();
    if (setup_menu::Toggle(Tr("Play with the mouse"), &mouse)) Controls::SetMouseEnabled(mouse);
    ImGui::TextDisabled(Tr("Click into the game to use the mouse, F10 frees it. Flick the mouse to swing."));
    float sensitivity = Controls::MouseSensitivity();
    if (setup_menu::Slider(Tr("Mouse swing sensitivity"), &sensitivity, 0.25f, 4.0f, "%.2f")) Controls::SetMouseSensitivity(sensitivity);
    setup_menu::Section(Tr("Assignment"));
    if (ImGui::BeginTable("bindings", 3, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(Tr("Action"), 0, 1.2f);
        ImGui::TableSetupColumn(Tr("Gamepad"));
        ImGui::TableSetupColumn(Tr("Keyboard and mouse"), 0, 1.3f);
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < Controls::kActions.size(); ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(Tr(Controls::kActions[i].label));
            ImGui::TableNextColumn();
            DrawBindingButton(Controls::Device::Gamepad, i);
            ImGui::TableNextColumn();
            DrawBindingButton(Controls::Device::Keyboard, i);
        }
        ImGui::EndTable();
    }
    if (ImGui::Button(Tr("Reset gamepad"))) Controls::ResetBindings(Controls::Device::Gamepad);
    ImGui::SameLine();
    if (ImGui::Button(Tr("Reset keyboard and mouse"))) Controls::ResetBindings(Controls::Device::Keyboard);
    setup_menu::Section(Tr("Vibration"));
    DrawRumbleSettings();
    setup_menu::Section(Tr("Wii Remote"));
    ImGui::TextUnformatted(Tr("A real Wii Remote with Nunchuk works as well:"));
    if (const Wiimote::SlotInfo remote = Wiimote::Slot(0); remote.attached) DrawWiiRemoteDetails(0, remote);
    DrawWiiRemoteSetup();
}

void DrawTextureSettings() {
    setup_menu::Section(Tr("Textures"));
    const uint32_t factor = aurora_get_texture_upscale();
    int choice = factor == 4 ? 2 : factor == 2 ? 1 : 0;
    if (ChoiceCombo(Tr("HD textures"), &choice, {"Off", "2x", "4x"})) {
        const uint32_t chosen = choice == 2 ? 4 : choice == 1 ? 2 : 0;
        aurora_set_texture_upscale(chosen);
        RuntimeConfigFile::SetTextureUpscale(chosen);
    }
    ImGui::TextDisabled(Tr("Enlarges the game's textures while it loads them. 4x takes up to 1 GB of video memory."));
    if (bool own = RuntimeConfigFile::TextureReplacements(true); setup_menu::Toggle(Tr("Use own texture files (restart required)"), &own)) {
        RuntimeConfigFile::SetTextureReplacements(own);
    }
    ImGui::BeginDisabled(!RuntimeConfigFile::TextureReplacements(true));
    if (bool dump = RuntimeConfigFile::TextureDumps(false); setup_menu::Toggle(Tr("Save the game's textures as files (restart required)"), &dump)) {
        RuntimeConfigFile::SetTextureDumps(dump);
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled(Tr("Own files come first. Folder texture_replacements, names as for Dolphin (tex1_...), DDS or PNG."));
}

void ApplyMenuLanguage() {
    if (SetTextLanguage(RuntimeConfigFile::MenuLanguage())) return;
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count); // in the order the user prefers them
    for (int i = 0; locales != nullptr && i < count; ++i) {
        if (locales[i]->language != nullptr && SetTextLanguage(locales[i]->language)) break;
    }
    SDL_free(locales);
}

void DrawPictureSettings() {
    if (setup_menu::Toggle(Tr("SMAA edge smoothing"), &g_smaa)) {
        RuntimeConfigFile::SetSmaa(g_smaa);
        ApplyPictureFilter();
    }
    if (setup_menu::Toggle(Tr("FSR 1 upscaling"), &g_fsr1)) {
        RuntimeConfigFile::SetFsr1(g_fsr1);
        ApplyPictureFilter();
    }
    ImGui::TextDisabled(Tr("Only acts while the resolution above is lower than the window."));
    if (setup_menu::Slider(Tr("Sharpening"), &g_sharpness, 0.0f, 1.0f, "%.2f")) ApplyPictureFilter();
    if (ImGui::IsItemDeactivatedAfterEdit()) RuntimeConfigFile::SetSharpness(g_sharpness);
    if (bool soft = !g_disableCopyFilter; setup_menu::Toggle(Tr("Soft picture like on the Wii"), &soft)) {
        g_disableCopyFilter = !soft;
        RuntimeConfigFile::SetDisableCopyFilter(g_disableCopyFilter);
        aurora_set_disable_copy_filter(g_disableCopyFilter);
    }
    ImGui::TextDisabled(Tr("The Wii blends lines against flicker on old TVs. Off is sharper."));
    DrawTextureSettings();
}

void DrawLanguageSetting() {
    constexpr std::array<std::string_view, 6> kMenu{"auto", "en", "de", "fr", "it", "es"};
    constexpr std::array<std::string_view, 5> kGame{"auto", "en", "fr", "it", "es"}; // the languages on the disc
    const auto place = [](const auto& names, const std::string& saved) {
        const auto found = std::find(names.begin(), names.end(), saved);
        return found == names.end() ? 0 : static_cast<int>(found - names.begin());
    };
    int choice = place(kMenu, RuntimeConfigFile::MenuLanguage());
    // The same label in every language, so whoever is lost finds it.
    if (ChoiceCombo("Language / Sprache / Langue", &choice, {"System", "English", "Deutsch", "Français", "Italiano", "Español"})) {
        RuntimeConfigFile::SetMenuLanguage(std::string(kMenu[static_cast<size_t>(choice)]));
        ApplyMenuLanguage();
    }
    choice = place(kGame, RuntimeConfigFile::GameLanguage());
    if (ChoiceCombo(Tr("Game language"), &choice, {"Like this menu", "English", "Français", "Italiano", "Español"})) {
        RuntimeConfigFile::SetGameLanguage(std::string(kGame[static_cast<size_t>(choice)]));
    }
    ImGui::TextDisabled(Tr("Texts and commentators in the game. Takes effect the next time the game starts."));
}

void DrawResolutionSetting() {
    const auto current = std::find_if(kResolutions.begin(), kResolutions.end(), [](const ResolutionItem& item) {
        return std::fabs(item.scale - g_resolutionScale) < 0.001f;
    });
    const bool own = g_ownResolution || current == kResolutions.end();
    if (setup_menu::BeginChoice(Tr("Resolution"), own ? Tr("Own value") : Tr(current->label))) {
        for (const auto& resolution : kResolutions) {
            ImGui::BeginDisabled(IsHighFrameRateMode() && IsHighResolutionScale(resolution.scale));
            if (ImGui::Selectable(Tr(resolution.label), !own && &resolution == &*current)) {
                g_ownResolution = false;
                SetResolutionScale(resolution.scale);
            }
            if (!own && &resolution == &*current) ImGui::SetItemDefaultFocus();
            ImGui::EndDisabled();
        }
        if (ImGui::Selectable(Tr("Own value"), own) && !own) {
            g_ownResolution = true;
            if (g_resolutionScale < 1.0f) SetResolutionScale(1.0f);
        }
        if (own) ImGui::SetItemDefaultFocus();
        ImGui::EndCombo();
    }
    if (!g_ownResolution && current != kResolutions.end()) return;
    static float s_scale = 1.0f; // while the slider is held
    static bool s_held = false;
    if (!s_held) s_scale = g_resolutionScale;
    setup_menu::Slider(Tr("Own value"), &s_scale, 1.0f, IsHighFrameRateMode() ? kMostScaleAtHighRates : 8.0f, "%.1fx", ImGuiSliderFlags_AlwaysClamp);
    s_held = ImGui::IsItemActive();
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        g_ownResolution = true; // also when the value is one from the list
        SetResolutionScale(std::round(s_scale * 10.0f) / 10.0f);
    }
}

std::string FpsText(uint32_t fps) { return std::to_string(fps) + " FPS"; }

std::string PictureFpsName(uint32_t fps) {
    if (fps == RuntimeConfigFile::kPictureFpsLikeScreen) return Tr("Like the screen");
    if (fps == 0) return Tr("Original (30)");
    return fps == kMostPictureFps ? FpsText(fps) + " (" + Tr("the most possible") + ")" : FpsText(fps);
}

void SetPictureFps(uint32_t fps) {
    g_pictureFps = fps;
    ApplyPictureFps();
    RuntimeConfigFile::SetPictureFps(fps);
    LimitResolutionForFrameRate();
    // Re-apply exclusive mode so the display refresh tracks the new target.
    if (aurora_get_display_mode() == AURORA_DISPLAY_MODE_EXCLUSIVE) aurora_set_display_mode(AURORA_DISPLAY_MODE_EXCLUSIVE);
}

void DrawFrameRateSettings() {
    static int s_ownFps = 60; // while the slider is held
    const bool listed = std::find(kPictureFps.begin(), kPictureFps.end(), g_pictureFps) != kPictureFps.end();
    const bool own = g_ownPictureFps || !listed;
    if (setup_menu::BeginChoice(Tr("Pictures per second"), own ? Tr("Own value") : PictureFpsName(g_pictureFps).c_str())) {
        for (const uint32_t fps : kPictureFps) {
            const bool selected = !own && g_pictureFps == fps;
            if (ImGui::Selectable(PictureFpsName(fps).c_str(), selected)) {
                g_ownPictureFps = false;
                SetPictureFps(fps);
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        if (ImGui::Selectable(Tr("Own value"), own) && !own) {
            g_ownPictureFps = true;
            SetPictureFps(std::clamp(PictureFps(), 60u, kMostPictureFps));
        }
        if (own) ImGui::SetItemDefaultFocus();
        ImGui::EndCombo();
    }
    if (g_ownPictureFps || !listed) {
        static bool s_held = false;
        if (!s_held) s_ownFps = static_cast<int>(g_pictureFps);
        setup_menu::Slider(Tr("Own value"), &s_ownFps, 60, static_cast<int>(kMostPictureFps), "%d", ImGuiSliderFlags_AlwaysClamp);
        s_held = ImGui::IsItemActive();
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            g_ownPictureFps = true; // also when the value is one from the list
            SetPictureFps(static_cast<uint32_t>(s_ownFps));
        }
    }
    ImGui::TextDisabled("%s", Tr("The game always calculates 30 pictures per second. The pictures in between are added, the speed stays the same."));
    if (setup_menu::Toggle(Tr("VSync"), &g_vsync)) {
        aurora_enable_vsync(g_vsync);
        RuntimeConfigFile::SetVsync(g_vsync);
    }
    // The debug overlay builds on the FPS readout, so it holds the checkbox on without
    // touching the saved show_fps value.
    bool showFps = g_showFps || g_debugOverlay;
    ImGui::BeginDisabled(g_debugOverlay);
    if (setup_menu::Toggle(Tr("Show FPS"), &showFps)) {
        g_showFps = showFps;
        RuntimeConfigFile::SetShowFps(g_showFps);
    }
    ImGui::EndDisabled();
    if (setup_menu::Toggle(Tr("Low-latency input (may stutter on slower PCs)"), &g_lateTickStart)) {
        VI_HLE_SetLateTickStart(g_lateTickStart);
        RuntimeConfigFile::SetLateTickStart(g_lateTickStart);
    }
    ImGui::TextDisabled(Tr("Reads your input just before each frame instead of right after the last one, cutting "
                        "input lag by about 10 ms. A frame that does not finish in time is shown one frame "
                        "late, so turn this off if you see stutter."));
}

void DrawSystemSettings() {
    DrawLanguageSetting();
    setup_menu::Section(Tr("Start and performance"));
    if (setup_menu::Toggle(Tr("Skip draws while shaders compile"), &g_skipUnreadyPipelines)) {
        GX_SYNC_INLINE();
        aurora_set_skip_unready_pipelines(g_skipUnreadyPipelines);
        RuntimeConfigFile::SetSkipUnreadyPipelines(g_skipUnreadyPipelines);
    }
    if (setup_menu::Toggle(Tr("Build shaders before the game starts"), &g_precompileShaders)) {
        RuntimeConfigFile::SetPrecompileShaders(g_precompileShaders);
    }
    if (setup_menu::Toggle(Tr("Show the start menu"), &g_showStartMenu)) RuntimeConfigFile::SetStartMenu(g_showStartMenu);
    if (setup_menu::Toggle(Tr("Skip the Wii Remote notice at startup"), &g_skipStrapScreen)) {
        RuntimeConfigFile::SetSkipStrapScreen(g_skipStrapScreen);
    }
    if (g_debugOptions) {
        ImGui::Separator();
        ImGui::TextUnformatted(Tr("Advanced"));
        if (setup_menu::Toggle(Tr("Advanced debug overlay"), &g_debugOverlay)) {
            PerfStats::SetOverlayEnabled(g_debugOverlay);
            RuntimeConfigFile::SetDebugOverlay(g_debugOverlay);
        }
        ImGui::TextDisabled(
            Tr("Frame time graphs for game frames and for every presented frame (interpolated included), "
            "interpolation health and renderer stats. Forces Show FPS on."));
#if defined(_WIN32)
        // The display vblank grid comes from DWM; elsewhere the option would do nothing.
        if (setup_menu::Toggle(Tr("Pace presents on display vblanks"), &g_vblankPacedPresents)) {
            aurora_set_vblank_paced_presents(g_vblankPacedPresents);
            RuntimeConfigFile::SetVblankPacedPresents(g_vblankPacedPresents);
        }
        ImGui::TextDisabled(Tr("With VSync and frame interpolation on Windows, times each present against the display's "
                            "refresh instead of the game's frame grid: short system stalls drop fewer frames."));
#endif
    }
    ImGui::Separator();
    ImGui::Text(Tr("Graphics API: %s"), GraphicsApiDisplayName());
}

void DrawDebugSettings() {
    ImGui::TextUnformatted(Tr("Jump to a level (for testing, progress in the current one is lost)"));
    ImGui::Separator();
    const uint32_t current = DebugRooms::Current();
    if (ImGui::MenuItem(Tr("End the tutorial"), nullptr, false, current == DebugRooms::kTutorialRoom)) {
        DebugRooms::Request(DebugRooms::kEndTutorial);
        SetTopBarVisible(false);
    }
    if (ImGui::MenuItem(Tr("Go to the boss (sets the points, waits for the gate)"), nullptr, false, current >= 0x100 && current < 0x600)) {
        DebugRooms::Request(DebugRooms::kGoToBoss);
        SetTopBarVisible(false);
    }
    ImGui::Separator();
    for (const DebugRooms::Room& room : DebugRooms::List()) {
        char label[64];
        std::snprintf(label, sizeof(label), "%03X  %s", room.id, room.name.c_str());
        if (ImGui::MenuItem(label, nullptr, room.id == current)) {
            DebugRooms::Request(room.id);
            SetTopBarVisible(false);
        }
    }
}

void DrawCheats() {
    setup_menu::Section(Tr("Cheats"));
    ImGui::TextDisabled("%s", Tr("Off again at the next start. What you reach with them is saved like everything else."));
    const auto toggle = [](const char* label, std::atomic<bool>& cheat) {
        if (bool on = cheat; setup_menu::Toggle(Tr(label), &on)) cheat = on;
    };
    toggle("Health stays full", Cheats::g_fullHealth);
    toggle("Never run out of tries", Cheats::g_keepLives);
    toggle("Chainsaw never runs dry", Cheats::g_fullSaw);
    toggle("Enemies fall at the first hit (not bosses)", Cheats::g_weakEnemies);
    if (g_startMenu) return; // the other two need a running level
    const uint32_t room = DebugRooms::Current();
    ImGui::BeginDisabled(room < 0x100 || room >= 0x600);
    if (setup_menu::Button(Tr("100,000 points"), Tr("Give"))) Cheats::GivePoints();
    if (setup_menu::Button(Tr("Straight to the boss"), Tr("Go"))) {
        DebugRooms::Request(DebugRooms::kGoToBoss);
        SetTopBarVisible(false);
    }
    ImGui::EndDisabled();
}

void DrawModSettings() {
    setup_menu::Section(Tr("Mods and texture packs"));
    const auto& mods = Mods::List();
    // Changing the list ends the loop, the next picture shows the new one.
    for (size_t i = 0; i < mods.size(); ++i) {
        const ModFiles::Mod& mod = mods[i];
        ImGui::PushID(mod.id.c_str());
        const std::string name = mod.version.empty() ? mod.title : mod.title + "  " + mod.version;
        bool on = mod.enabled, changed = false;
        ImGui::BeginDisabled(!mod.problem.empty());
        if (setup_menu::Toggle(name.c_str(), &on)) {
            GX_SYNC_INLINE();
            Mods::SetEnabled(i, on);
        }
        ImGui::EndDisabled();
        if (!mod.problem.empty()) {
            ImGui::TextDisabled("%s", Tr(mod.problem.c_str()));
        } else {
            if (!mod.description.empty()) ImGui::TextDisabled("%s", mod.description.c_str());
            if (!mod.author.empty()) ImGui::TextDisabled(Tr("By %s"), mod.author.c_str());
            ImGui::TextDisabled("%s", Mods::FilesNeedRestart(i) ? Tr("Works after the next start of the game.")
                                      : mod.files ? Tr("Replaces files of the game. Works from the start of the game on.")
                                                  : Tr("New textures. Works at once."));
            if (const auto conflict = ModFiles::FindConflict(mods, i)) {
                ImGui::TextDisabled(Tr("%zu things also come from %s, which is further up and wins."), conflict->count, mods[conflict->with].title.c_str());
            }
        }
        if (i > 0 && setup_menu::Button(Tr("Order"), Tr("Move up"))) {
            GX_SYNC_INLINE();
            Mods::MoveUp(i);
            changed = true;
        }
        ImGui::PopID();
        if (changed) return;
    }
    if (mods.empty()) ImGui::TextDisabled("%s", Tr("There is no mod yet."));
    if (setup_menu::Button(Tr("Changed something in the folder?"), Tr("Load again"))) {
        GX_SYNC_INLINE();
        Mods::Reload();
        return;
    }
    static const std::string folder = RuntimeConfigFile::PathToUtf8(Mods::Root());
    ImGui::TextDisabled("%s", Tr("Each mod is a folder or a ZIP file in the mods folder:"));
    ImGui::TextDisabled("%s", folder.c_str());
}

// Empty again as soon as a folder could be opened.
const char* g_folderProblem = "";

void FolderRow(const char* label, const std::filesystem::path& folder) {
    if (setup_menu::Button(label, Tr("Open"))) {
        std::error_code error;
        std::filesystem::create_directories(folder, error); // the mods folder may not exist yet
        std::string url = "file://";
        const std::u8string text = folder.generic_u8string();
        if (!text.empty() && text.front() != u8'/') url += '/'; // C:/...
        for (const char8_t c : text) {
            const auto byte = static_cast<unsigned char>(c);
            char escaped[4];
            if (std::isalnum(byte) != 0 || std::strchr("/:-_.~", byte) != nullptr) url += static_cast<char>(byte);
            else url += (std::snprintf(escaped, sizeof(escaped), "%%%02X", byte), escaped);
        }
        g_folderProblem = SDL_OpenURL(url.c_str()) ? "" : "The folder could not be opened.";
    }
    ImGui::TextDisabled("%s", RuntimeConfigFile::PathToUtf8(folder).c_str());
}

void DrawGameFiles() {
    static const std::filesystem::path root = RuntimeConfigFile::ResolvedDvdRoot();
    static const GameFiles::Disc disc = GameFiles::ReadDisc(root);
    static std::optional<GameFiles::Report> report;
    setup_menu::Section(Tr("Disc"));
    if (disc.id == "RZZP8P" && disc.revision == 0) ImGui::TextUnformatted(Tr("MadWorld for Europe (RZZP8P), the supported version"));
    else ImGui::TextUnformatted(Tr("This is not MadWorld for Europe (RZZP8P, revision 0)."));
    if (setup_menu::Button(Tr("Are all files there?"), Tr("Check"))) report = GameFiles::Check(root);
    if (!report) {
        ImGui::TextDisabled("%s", Tr("Compares names and sizes with the list on the disc."));
    } else if (!report->readable) {
        ImGui::TextUnformatted(Tr("The list of files on the disc (sys/fst.bin) cannot be read."));
    } else if (report->missing + report->wrongSize == 0) {
        ImGui::Text(Tr("All %zu files are there with the right size."), report->files);
    } else {
        ImGui::Text(Tr("%zu files are missing, %zu have the wrong size. The first one: %s"), report->missing, report->wrongSize, report->first.c_str());
    }
    FolderRow(Tr("Files of the disc"), root);
    setup_menu::Section(Tr("Your files"));
    static const std::filesystem::path saves = RuntimeConfigFile::NandRoot().empty() ? RuntimeNandPath::ManagedNandRootPath() : RuntimeNandPath::ResolveConfiguredPath(RuntimeConfigFile::NandRoot());
    static const std::filesystem::path settings = RuntimeConfigFile::ResolveConfigPath().parent_path(), mods = Mods::Root();
    FolderRow(Tr("Saved games"), saves);
    FolderRow(Tr("Settings"), settings);
    FolderRow(Tr("Mods"), mods);
    if (*g_folderProblem != 0) ImGui::TextUnformatted(Tr(g_folderProblem));
}

constexpr std::array<setup_menu::Page, 8> kSetupPages{{
    {"GRAPHICS", [] { setup_menu::Section(Tr("Picture")); DrawResolutionSetting(); DrawPictureSettings(); DrawGraphicsSettings(); }},
    {"FRAME RATE", DrawFrameRateSettings},
    {"CONTROLS", DrawControlSettings},
    // The rebind prompt belongs to the page that opens it, so the page stays behind it.
    {"SOUND", [] { DrawAudioSettings(); DrawRebindPrompt(); }},
    {"GAME AIDS", DrawCheats},
    {"MODS", DrawModSettings},
    {"SYSTEM", DrawSystemSettings},
    {"DEBUG", DrawDebugSettings},
}};
constexpr std::array<setup_menu::Page, 1> kFilesPage{{{"GAME FILES", DrawGameFiles}}};

void DrawSetupMenu() {
    if (!g_topBarVisible) return;
    // The last page jumps around in the running game, so the start menu leaves it out.
    std::span<const setup_menu::Page> pages(kSetupPages.data(), kSetupPages.size() - (g_startMenu ? 1 : 0));
    static int s_filesPage = 0;
    const bool files = g_startMenu && g_filesOpen;
    if (files) pages = kFilesPage;
    switch (setup_menu::Draw(pages, files ? s_filesPage : g_setupPage, std::exchange(g_setupOpened, false), !g_startMenu)) {
    case setup_menu::Action::Close: SetTopBarVisible(false); break;
    case setup_menu::Action::Quit: g_exitPromptOpen = true; break;
    case setup_menu::Action::None: break;
    }
}

// While something of ours is open the game gets no input.
bool OverlayOpen() {
    return g_startMenu || g_topBarVisible || g_exitPromptOpen || g_restartPromptOpen || g_popupOpen;
}

bool IsToggleKey(const SDL_Event& event, SDL_Scancode code) {
    return event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode == code;
}

bool IsMenuKey(const SDL_Event& event) { return IsToggleKey(event, SDL_SCANCODE_F10) || IsToggleKey(event, SDL_SCANCODE_F1); }

// Both sticks pressed in, or Back and Start: no single button is free on a gamepad.
bool IsGamepadToggle(const SDL_Event& event) {
    if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN) return false;
    const auto other = event.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK    ? SDL_GAMEPAD_BUTTON_RIGHT_STICK
                       : event.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK ? SDL_GAMEPAD_BUTTON_LEFT_STICK
                       : event.gbutton.button == SDL_GAMEPAD_BUTTON_BACK        ? SDL_GAMEPAD_BUTTON_START
                       : event.gbutton.button == SDL_GAMEPAD_BUTTON_START       ? SDL_GAMEPAD_BUTTON_BACK
                                                                                : SDL_GAMEPAD_BUTTON_INVALID;
    SDL_Gamepad* pad = other != SDL_GAMEPAD_BUTTON_INVALID ? SDL_GetGamepadFromID(event.gbutton.which) : nullptr;
    return pad != nullptr && SDL_GetGamepadButton(pad, other);
}

bool IsMouseActivity(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_WHEEL:
        return true;
    default:
        return false;
    }
}

// Runs on the thread that pumps SDL events (the same one that calls Draw), so
// the SDL cursor calls are safe here.
// WIICOMPILED_FRAME_TRACE=1: every ten seconds the slowest pictures, and each one that came far too late.
void TraceFrameTime() {
    static const char* const trace = std::getenv("WIICOMPILED_FRAME_TRACE");
    if (trace == nullptr || *trace != '1') return;
    static const Clock::time_point start = Clock::now();
    static Clock::time_point last = start, reported = start;
    static std::vector<float> times;
    const Clock::time_point now = Clock::now();
    const float ms = std::chrono::duration<float, std::milli>(now - last).count();
    const auto at = std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
    last = now;
    times.push_back(ms);
    if (ms > 50.0f) RT_LOG(RT_TAG_HLE) << "frame trace: " << at << " ms, picture took " << ms << " ms" << std::endl;
    if (now - reported < std::chrono::seconds(10)) return;
    reported = now;
    std::sort(times.begin(), times.end());
    RT_LOG(RT_TAG_HLE) << "frame trace: " << at << " ms, " << times.size() << " pictures, median " << times[times.size() / 2]
                       << ", 99% " << times[times.size() * 99 / 100] << ", worst " << times.back() << std::endl;
    times.clear();
}

void UpdateCursorAutoHide() {
    const bool shouldHide =
        !g_topBarVisible && Clock::now() - g_lastMouseActivity >= kCursorAutoHideDelay;
    if (shouldHide == g_cursorHidden) {
        return;
    }
    g_cursorHidden = shouldHide;
    // ImGui_ImplSDL3_NewFrame calls SDL_ShowCursor every frame unless this flag is set.
    if (shouldHide) {
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        SDL_HideCursor();
    } else {
        ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
        SDL_ShowCursor();
    }
}

// Alt+Enter toggles the display mode inside aurora without going through the
// F10 combo, so the active mode is compared against the last persisted one
// every frame and written back on change.
void PersistDisplayModeIfChanged() {
    const int active = static_cast<int>(aurora_get_display_mode());
    if (active == g_displayMode) {
        return;
    }
    g_displayMode = active;
    RuntimeConfigFile::SetDisplayMode(std::string(kDisplayModeConfigNames[static_cast<size_t>(active)]));
}

void DrawMenus() {
    DrawSetupMenu();
    DrawExitPrompt();
    DrawRestartPrompt();
    controller_mapping_wizard::Draw();
    g_popupOpen = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
}

void ApplyInputBlockState() {
    const bool blocked = controller_mapping_wizard::IsActive() || g_rebind.active ||
                         g_exitPromptOpen || g_restartPromptOpen || g_topBarVisible || StartupScreenVisible();
    PADBlockInput(blocked);
    InputBindings::SetInputBlocked(blocked);
}
} // namespace

void ShowStartMenu() noexcept {
    const char* override = std::getenv("WIICOMPILED_START_MENU");
    if (!(override != nullptr && *override != '\0' ? std::string_view(override) != "0" : g_showStartMenu)) return;
    constexpr ImGuiConfigFlags kNavigation = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    g_startMenu = true;
    bool opened = true;
    auto action = setup_menu::StartAction::None;
    RT_LOG(RT_TAG_RUNTIME) << "start menu: open" << std::endl;
    while (action != setup_menu::StartAction::Play) {
        UpdateAuroraAndProcessEvents();
        if (aurora_begin_frame()) {
            PersistDisplayModeIfChanged();
            {
                const setup_menu::Theme theme;
                if (g_topBarVisible) {
                    action = setup_menu::StartAction::None; // done with, or "back" would open the settings again
                    DrawMenus();
                    opened = true; // the cursor returns to the entry it left
                } else {
                    ImGui::GetIO().ConfigFlags |= kNavigation;
                    action = setup_menu::DrawStartMenu(std::exchange(opened, false), g_precompileShaders ? aurora_get_queued_pipeline_count() : 0);
                }
            }
            aurora_end_frame();
        }
        if (action == setup_menu::StartAction::Settings || action == setup_menu::StartAction::Files) {
            g_filesOpen = action == setup_menu::StartAction::Files;
            SetTopBarVisible(true);
        }
        if (action == setup_menu::StartAction::Quit) ExitForAuroraWindowClose();
        SDL_Delay(4);
    }
    g_startMenu = false;
    ImGui::GetIO().ConfigFlags &= ~kNavigation;
    RT_LOG(RT_TAG_RUNTIME) << "start menu: play" << std::endl;
}

void PrecompileShaders() noexcept {
    const char* override = std::getenv("WIICOMPILED_PRECOMPILE");
    const bool enabled = override != nullptr && *override != '\0' ? std::string_view(override) != "0" : g_precompileShaders;
    const uint32_t total = aurora_get_queued_pipeline_count();
    // Built here or, on request, during play: either way the start screen no longer waits for them.
    g_bootShadersReady.store(true, std::memory_order_release);
    if (!enabled || total == 0) return;
    const auto start = Clock::now();
    g_precompiling = true;
    uint32_t queued = total;
    while (!g_precompileSkipped && (queued = aurora_get_queued_pipeline_count()) != 0) {
        UpdateAuroraAndProcessEvents();
        // A warm driver cache finishes at once; don't flash a screen for that.
        if (Clock::now() - start > std::chrono::milliseconds(400) && aurora_begin_frame()) {
            setup_menu::DrawShaderProgress(total - std::min(queued, total), total);
            aurora_end_frame();
        }
        SDL_Delay(8);
    }
    g_precompiling = false;
    RT_LOG(RT_TAG_RUNTIME) << "shaders before start: " << total - std::min(queued, total) << " of " << total << " in "
                           << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count() << " ms"
                           << (g_precompileSkipped ? " (skipped)" : "") << std::endl;
}

void RequestSetupPage(int page) noexcept { g_requestedSetupPage = page; }

void InitializeRuntimeSettings() noexcept {
    setup_menu::LoadFonts();
    ApplyMenuLanguage();
    Mods::ApplyTextures();
    PAD_HLE_SetRumbleEnabled(g_rumbleEnabled);
    InputBindings::Reload();
    controller_mapping_wizard::LoadPersistedMappings();
    ApplyConfiguredMappings();
    AudioBackend::Instance().SetMasterVolume(static_cast<float>(g_audioVolumePercent) / 100.0f);
    AudioBackend::Instance().SetMuted(g_audioMuted);
    MusicAttenuation::SetMusicVolume(static_cast<float>(g_musicVolumePercent) / 100.0f);
    MusicAttenuation::SetSoundEffectsVolume(static_cast<float>(g_soundEffectsVolumePercent) / 100.0f);
    MusicAttenuation::SetUiVolume(static_cast<float>(g_uiVolumePercent) / 100.0f);
    MusicAttenuation::SetVoicesVolume(static_cast<float>(g_voicesVolumePercent) / 100.0f);
    MusicAttenuation::SetEnabled(g_attenuateMusicWhenMediaPlays);
#if defined(__APPLE__)
    aurora_set_metalfx_spatial(g_metalFxSpatialUpscaling);
#endif
    LimitResolutionForFrameRate();
    ApplyPictureFps();
    aurora_set_display_mode(static_cast<AuroraDisplayMode>(g_displayMode));
    g_displayMode = static_cast<int>(aurora_get_display_mode());
    ApplyPictureFilter();
    aurora_set_texture_upscale(RuntimeConfigFile::TextureUpscale(4));
    Prompts::Install();
    aurora_set_disable_copy_filter(g_disableCopyFilter);
    aurora_set_skip_unready_pipelines(g_skipUnreadyPipelines);
    VI_HLE_SetLateTickStart(g_lateTickStart);
    aurora_set_vblank_paced_presents(g_vblankPacedPresents);
    g_strapInputAccepted.store(false, std::memory_order_relaxed);
    g_startupDismissFrame.store(UINT64_MAX, std::memory_order_relaxed);
    g_bootShadersReady.store(false, std::memory_order_relaxed);
    g_bootShaderWaitStart = {};
    PADBlockInput(false);
    InputBindings::SetInputBlocked(false);
}

void HandleEvents(const AuroraEvent* events) noexcept {
    if (!events) {
        return;
    }
    bool sticksUsed = false; // pressed at the same moment, both events see the other stick down: count them once
    for (const AuroraEvent* ev = events; ev->type != AURORA_NONE; ++ev) {
        if (ev->type == AURORA_CONTROLLER_ADDED || ev->type == AURORA_CONTROLLER_REMOVED) {
            g_configuredControllerIndices.fill(std::numeric_limits<int32_t>::min());
        }
        if (ev->type != AURORA_SDL_EVENT) {
            continue;
        }
        if (g_precompiling) {
            g_precompileSkipped |= IsToggleKey(ev->sdl, SDL_SCANCODE_RETURN) || IsToggleKey(ev->sdl, SDL_SCANCODE_ESCAPE) ||
                                   ev->sdl.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            continue;
        }
        controller_mapping_wizard::HandleSdlEvent(ev->sdl);
        const bool capturing = Controls::Capturing();
        Controls::HandleEvent(ev->sdl, OverlayOpen());
        if (capturing) {
            if (IsMenuKey(ev->sdl)) Controls::CancelCapture();
            continue;
        }
        if (g_rebind.active && (IsToggleKey(ev->sdl, SDL_SCANCODE_BACKSPACE) ||
                                IsToggleKey(ev->sdl, SDL_SCANCODE_DELETE))) {
            CompleteRebind(g_rebind.kind == RebindKind::Controller ? PAD_NATIVE_BUTTON_DISABLED
                                                                  : static_cast<uint32_t>(PAD_KEY_INVALID));
        }
        const bool sticks = !sticksUsed && IsGamepadToggle(ev->sdl);
        sticksUsed |= sticks;
        if (!g_rebind.active && (IsMenuKey(ev->sdl) || sticks)) {
            SetTopBarVisible(!g_topBarVisible);
            ApplyInputBlockState();
        }
        if (!g_rebind.active && g_muteHotkey != PAD_KEY_INVALID &&
            IsToggleKey(ev->sdl, static_cast<SDL_Scancode>(g_muteHotkey))) {
            g_audioMuted = !g_audioMuted;
            AudioBackend::Instance().SetMuted(g_audioMuted);
            RuntimeConfigFile::SetAudioMuted(g_audioMuted);
        }
        if (!g_rebind.active && IsToggleKey(ev->sdl, SDL_SCANCODE_ESCAPE)) {
            if (g_restartPromptOpen) {
                g_restartPromptOpen = false;
            } else if (g_exitPromptOpen) {
                g_exitPromptOpen = false;
            } else if (g_topBarVisible) {
                // An open list or prompt closes first; ImGui handles that itself.
                if (!g_popupOpen) SetTopBarVisible(false);
            }
            ApplyInputBlockState();
        }
        if (IsMouseActivity(ev->sdl)) {
            g_lastMouseActivity = Clock::now();
        }
    }
}

void ReleaseControllers() noexcept {
    // Aurora drives the LED white on first PADRead and never clears it, and the
    // exit paths terminate the process outright, so do it here.
    bool queued = false;
    for (uint32_t port = 0; port < PAD_MAX_CONTROLLERS; ++port) {
        const s32 index = PADGetIndexForPort(port);
        if (index < 0) continue;
        if (SDL_Gamepad* pad = PADGetSDLGamepadForIndex(static_cast<u32>(index))) {
            SDL_SetGamepadLED(pad, 0, 0, 0);
            queued = true;
        }
    }
    constexpr std::array<uint32_t, PAD_MAX_CONTROLLERS> stopAll{
        PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD, PAD_MOTOR_STOP_HARD};
    PADControlAllMotors(stopAll.data());
    Wiimote::Shutdown();
    // SDL hands LED and rumble reports to its own HIDAPI sender thread rather
    // than writing them here, so without this the process dies before the
    // controller ever receives them.
    if (queued) SDL_Delay(120);
}

void Draw() noexcept {
    // ImGui is only touched on this thread; the render worker replays a frozen copy.
    ApplyConfiguredMappings();
    PersistDisplayModeIfChanged();
    Controls::UpdateMouseCapture(OverlayOpen());
    TraceFrameTime();
    UpdateCursorAutoHide();
    UpdateBootShaderState();
    if (const int page = g_requestedSetupPage.exchange(-1); page >= 0) {
        g_setupPage = page;
        SetTopBarVisible(true);
    }
    if (g_topBarVisible || g_exitPromptOpen || g_restartPromptOpen || controller_mapping_wizard::IsActive() ||
        ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        const setup_menu::Theme theme;
        DrawMenus();
    }
    if (!StartupScreenVisible() && !g_topBarVisible) {
        DrawShaderCompilationStatus(0.0f);
    }
    if (!g_topBarVisible) {
        DrawFpsOverlay(0.0f);
    }
    ApplyInputBlockState();
    DrawStartupScreen();
}

bool StartupScreenVisible() noexcept {
    return !g_strapInputAccepted.load(std::memory_order_acquire) ||
           !g_bootShadersReady.load(std::memory_order_acquire) ||
           g_presentedFrame < g_startupDismissFrame.load(std::memory_order_relaxed);
}

bool PausesGame() noexcept { return OverlayOpen() || controller_mapping_wizard::IsActive(); }

void NotifyStrapInputAccepted() noexcept {
    bool expected = false;
    if (g_strapInputAccepted.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        g_startupDismissFrame.store(g_presentedFrame + kStrapTransitionCoverFrames,
                                    std::memory_order_release);
    }
}

void AdvancePresentedFrame() noexcept { ++g_presentedFrame; }
} // namespace settings_overlay
