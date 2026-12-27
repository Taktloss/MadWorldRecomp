#pragma once

#include <span>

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
Action Draw(std::span<const Page> pages, int& page, bool justOpened);

// Title logo while the game itself has no picture yet.
void DrawStartScreen();
// Full-screen progress while the shaders are built before the game starts.
void DrawShaderProgress(unsigned done, unsigned total);

} // namespace setup_menu
