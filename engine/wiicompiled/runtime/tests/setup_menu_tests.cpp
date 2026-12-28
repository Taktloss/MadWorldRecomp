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
    {"ONE", [] { setup_menu::Toggle("first", &g_first); setup_menu::Toggle("second", &g_second); setup_menu::Slider("level", &g_level, 0.0f, 1.0f, "%.2f"); }},
    {"TWO", [] { setup_menu::Slider("level", &g_level, 0.0f, 1.0f, "%.2f"); setup_menu::Toggle("second", &g_second);
                if (setup_menu::BeginChoice("choice", "x")) { g_comboOpen = true; ImGui::Selectable("x"); ImGui::EndCombo(); } }},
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

    // The start menu: arrows, gamepad and mouse reach all four entries.
    using setup_menu::StartAction;
    StartAction started{};
    const auto startFrames = [&](bool opened, int frames = 4) {
        for (int i = 0; i < frames; ++i) {
            ImGui::NewFrame();
            {
                const setup_menu::Theme theme;
                if (const auto a = setup_menu::DrawStartMenu(opened && i == 0, 12); a != StartAction::None) started = a;
            }
            ImGui::Render();
        }
    };
    const auto startPress = [&](ImGuiKey key) {
        started = {};
        io.AddKeyEvent(key, true); startFrames(false);
        io.AddKeyEvent(key, false); startFrames(false);
    };
    for (const auto [up, down, use] : {std::array{ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_Enter},
                                       std::array{ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadFaceDown}}) {
        for (int i = 0; i < 3; ++i) { ImGui::NewFrame(); ImGui::Render(); }
        started = {};
        startFrames(true);
        Check(started == StartAction::None, "the start menu waits");
        startPress(use);
        Check(started == StartAction::Play, "the first press plays");
        startPress(down);
        startPress(use);
        Check(started == StartAction::Settings, "below it are the settings");
        startPress(down);
        startPress(use);
        Check(started == StartAction::Files, "then the game files");
        startPress(down);
        startPress(use);
        Check(started == StartAction::Quit, "and last quit");
        startPress(up);
        startPress(up);
        startPress(up);
    }
    int clicked = 0;
    for (float y = 250; y < 470; y += 12) {
        started = {};
        io.AddMousePosEvent(427, y); startFrames(false);
        io.AddMouseButtonEvent(0, true); startFrames(false);
        io.AddMouseButtonEvent(0, false); startFrames(false);
        clicked |= 1 << static_cast<int>(started);
    }
    Check((clicked & 0b11110) == 0b11110, "the mouse reaches all four");
    MoveMouse(-1, -1);

    // One marked entry at a time, whatever was used before (the yellow frame is counted by its corners).
    const auto yellow = [] {
        int corners = 0;
        const ImDrawData* data = ImGui::GetDrawData();
        for (const ImDrawList* list : data->CmdLists)
            for (const ImDrawVert& v : list->VtxBuffer) corners += v.col == IM_COL32(247, 190, 22, 255);
        return corners;
    };
    startPress(ImGuiKey_UpArrow);
    startPress(ImGuiKey_UpArrow);
    startPress(ImGuiKey_UpArrow);
    const int one = yellow();
    float settingsY = 0;
    for (float y = 250; y < 470 && settingsY == 0; y += 12) {
        started = {};
        io.AddMousePosEvent(427, y); startFrames(false);
        io.AddMouseButtonEvent(0, true); startFrames(false);
        io.AddMouseButtonEvent(0, false); startFrames(false);
        if (started == StartAction::Settings) settingsY = y;
    }
    startPress(ImGuiKey_UpArrow);
    io.AddMousePosEvent(429, settingsY); startFrames(false, 10); // moves there, then rests
    Check(one > 0 && yellow() == one, "the mouse resting on an entry marks only that one");
    startPress(ImGuiKey_Enter);
    Check(started == StartAction::Settings, "and Enter uses the marked one");
    startPress(ImGuiKey_DownArrow);
    Check(yellow() == one, "keys take the mark away from the mouse");
    startPress(ImGuiKey_Enter);
    Check(started == StartAction::Files, "and go on from there");
    Open(0);
    Press(ImGuiKey_DownArrow);
    const int single = yellow();
    bool never = true;
    for (float y = 150; y < 440; y += 6) { MoveMouse(80, y); never = never && yellow() <= single; }
    Check(single > 0 && never, "the settings list marks one entry as well");

    // The mouse on a control of the page: the switch at the right end reacts like its name on the left.
    Open(0);
    for (const float x : {320.0f, 790.0f}) {
        bool hit = false;
        for (float y = 60; y < 200 && !hit; y += 8) { g_first = false; Click(x, y); hit = g_first; }
        Check(hit, "a click on the name or the switch flips it");
    }

    Check(std::strcmp(Tr("SOUND"), "SOUND") == 0, "English by default");
    SetTextLanguage("de");
    Check(std::strcmp(Tr("SOUND"), "TON") == 0 && std::strcmp(Tr("no such text"), "no such text") == 0,
          "German when chosen, unknown texts as they are");
    Open(0);
    Press(ImGuiKey_GamepadR1);
    Check(g_page == 1, "the menu works the same in German");
    Check(SetTextLanguage("es") && TextLanguage() == "es" && std::strcmp(Tr("SOUND"), "SONIDO") == 0, "Spanish when chosen");
    Check(!SetTextLanguage("xx") && std::strcmp(Tr("SOUND"), "SOUND") == 0, "English for unknown languages");
    return g_failed != 0;
}
