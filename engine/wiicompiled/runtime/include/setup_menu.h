#pragma once

#include <span>

#include <imgui.h>

// The full-screen setup menu: title logo from the user's disc, section list on the left, the
// selected section's settings on the right. The settings themselves live in settings_overlay.cpp.
namespace setup_menu {

struct Page {
    const char* title;
    void (*draw)();
};

enum class Action { None, Close, Quit };

// Adds the menu fonts. Call once, before the first ImGui frame.
void LoadFonts();
// Menu colours, fonts and sizes for everything drawn while an instance lives.
class Theme {
public:
    Theme();
    ~Theme();
    Theme(const Theme&) = delete;
    Theme& operator=(const Theme&) = delete;

private:
    float m_fontScale;
};
// Draws one frame. "justOpened" puts the keyboard/gamepad cursor on the current page.
// Whether the hints should name gamepad buttons.
bool GamepadLastUsed();
// "inGame" is false for the settings opened from the start menu: there is no game to resume or quit yet.
Action Draw(std::span<const Page> pages, int& page, bool justOpened, bool inGame = true);

enum class StartAction { None, Play, Settings, Files, Quit };
// The menu before the game starts. "waiting" shaders are still being built in the background.
StartAction DrawStartMenu(bool justOpened, unsigned waiting);

// Controls for the pages: the name on the left, the control on the right, the whole line reacts. The
// line lights up under the mouse and carries the gamepad/keyboard cursor, so nothing draws a second frame.
void Section(const char* title);
bool Toggle(const char* label, bool* value);
bool Slider(const char* label, int* value, int low, int high, const char* format, ImGuiSliderFlags flags = 0);
bool Slider(const char* label, float* value, float low, float high, const char* format, ImGuiSliderFlags flags = 0);
// Like ImGui::BeginCombo: when it returns true, add the entries and call ImGui::EndCombo.
bool BeginChoice(const char* label, const char* shown);
bool Button(const char* label, const char* caption);

// Title logo while the game itself has no picture yet.
void DrawStartScreen();
// Full-screen progress while the shaders are built before the game starts.
void DrawShaderProgress(unsigned done, unsigned total);

} // namespace setup_menu
