// Drives the setup menu without a window: arrow keys, gamepad and mouse must reach everything.
#include "menu_text.h"
#include "setup_menu.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <aurora/imgui.h>
#include <imgui.h>

extern "C" ImTextureID aurora_imgui_add_texture(uint32_t, uint32_t, const void*) { return 1; }

namespace {
bool g_first = false, g_second = false;
float g_level = 0.5f, g_scroll = 0;
bool g_comboOpen = false;
setup_menu::Action g_action{};
constexpr std::array<setup_menu::Page, 3> kPages{{
    {"ONE", [] { ImGui::Checkbox("first", &g_first); ImGui::Checkbox("second", &g_second); ImGui::SliderFloat("level", &g_level, 0, 1); }},
    {"TWO", [] { ImGui::SliderFloat("level", &g_level, 0, 1); ImGui::Checkbox("second", &g_second);
                if (ImGui::BeginCombo("choice", "x")) { g_comboOpen = true; ImGui::Selectable("x"); ImGui::EndCombo(); } }},
    {"THREE", [] { for (int i = 0; i < 60; ++i) ImGui::MenuItem("entry"); g_scroll = ImGui::GetScrollY(); }},
}};
int g_page = 0;

void Frame(bool opened = false) {
    ImGui::NewFrame();
    {
    const setup_menu::Theme theme;
    g_comboOpen = false;
    if (const auto action = setup_menu::Draw(kPages, g_page, opened); action != setup_menu::Action::None) g_action = action;
    }
    ImGui::Render();
}
void Press(ImGuiKey key) {
    ImGui::GetIO().AddKeyEvent(key, true);
    for (int i = 0; i < 4; ++i) Frame();
    ImGui::GetIO().AddKeyEvent(key, false);
    for (int i = 0; i < 4; ++i) Frame();
}
void MoveMouse(float x, float y) {
    ImGui::GetIO().AddMousePosEvent(x, y);
    for (int i = 0; i < 3; ++i) Frame();
}
void Click(float x, float y) {
    MoveMouse(x, y);
    ImGui::GetIO().AddMouseButtonEvent(0, true);
    for (int i = 0; i < 3; ++i) Frame();
    ImGui::GetIO().AddMouseButtonEvent(0, false);
    for (int i = 0; i < 3; ++i) Frame();
}
// Finds a list entry by trying: the layout may change, the order may not.
bool ClickPage(int wanted) {
    for (float y = 60; y < 460; y += 12) {
        g_action = {};
        MoveMouse(80, y);
        if (g_page == wanted) return false; // hovering alone must not turn the page
        Click(80, y);
        if (g_page == wanted) return true;
    }
    return false;
}
int g_failed = 0;
void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    g_failed += !ok;
}
void Open(int page) {
    g_page = page;
    g_first = g_second = false;
    g_level = 0.5f;
    g_action = {};
    for (int i = 0; i < 3; ++i) { ImGui::NewFrame(); ImGui::Render(); }
    Frame(true);
    for (int i = 0; i < 4; ++i) Frame();
}
} // namespace

int main() {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {854, 480};
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    setup_menu::LoadFonts();
    io.Fonts->Build();

    for (const auto [right, down, left, use] : {std::array{ImGuiKey_RightArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_Space},
                                                std::array{ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadFaceDown}}) {
        Open(0);
        Press(right);
        Press(use);
        Check(g_page == 0 && g_first, "right enters the page at its first entry");
        Press(down);
        Press(use);
        Check(g_page == 0 && g_second, "down reaches the second entry");
        Press(left);
        Press(down);
        Check(g_page == 1, "left returns to the list, down selects the next page");
        Press(right);
        Press(down);
        Press(use);
        Check(g_page == 1 && !g_second, "the slider page works the same way");
        Check(g_level == 0.5f, "moving through does not change the slider");
    }
    using setup_menu::Action;
    Open(0);
    Press(ImGuiKey_GamepadR1);
    Check(g_page == 1, "RB turns to the next page");
    Check(setup_menu::GamepadLastUsed() && io.NavVisible, "the hint names gamepad buttons and the cursor shows");
    Press(ImGuiKey_GamepadL1);
    Press(ImGuiKey_GamepadL1);
    Check(g_page == 2, "LB turns back, past the first page to the last");
    Press(ImGuiKey_GamepadDpadUp);
    Check(g_page == 1, "after turning, the cursor is on the page's entry");
    Press(ImGuiKey_GamepadDpadRight);
    Press(ImGuiKey_GamepadFaceRight);
    Check(g_action == Action::None, "B in a page does not close the menu");
    Press(ImGuiKey_GamepadDpadUp);
    Check(g_page == 0, "B in a page goes back to the list");
    Press(ImGuiKey_GamepadFaceRight);
    Check(g_action == Action::Close, "B in the list closes the menu");

    Open(1);
    Press(ImGuiKey_GamepadDpadRight);
    Press(ImGuiKey_GamepadDpadDown);
    Press(ImGuiKey_GamepadDpadDown);
    Press(ImGuiKey_GamepadFaceDown);
    Check(g_comboOpen, "A opens a list of choices");
    Press(ImGuiKey_GamepadFaceRight);
    Check(!g_comboOpen && g_action == Action::None, "B closes only the list of choices");
    Press(ImGuiKey_GamepadFaceDown);
    Check(g_comboOpen, "and the cursor is still on it");
    Press(ImGuiKey_GamepadFaceRight);
    Press(ImGuiKey_GamepadFaceLeft);
    Press(ImGuiKey_GamepadFaceRight);
    Press(ImGuiKey_GamepadFaceRight);
    Check(g_action == Action::Close, "X does no harm, B twice leaves");

    Open(0);
    Check(ClickPage(2), "a click on an entry opens its page, hovering does not");
    MoveMouse(600, 240);
    Check(!setup_menu::GamepadLastUsed(), "the hint follows the mouse");
    const float before = g_scroll;
    io.AddMouseWheelEvent(0, -3);
    for (int i = 0; i < 20; ++i) Frame();
    Check(g_scroll > before, "the wheel scrolls the page");
    MoveMouse(-1, -1);

    Check(std::strcmp(Tr("SOUND"), "SOUND") == 0, "English by default");
    SetMenuGerman(true);
    Check(std::strcmp(Tr("SOUND"), "TON") == 0 && std::strcmp(Tr("no such text"), "no such text") == 0,
          "German when chosen, unknown texts as they are");
    Open(0);
    Press(ImGuiKey_GamepadR1);
    Check(g_page == 1, "the menu works the same in German");
    return g_failed != 0;
}
