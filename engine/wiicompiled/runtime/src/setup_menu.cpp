#include "setup_menu.h"

#include "disc_logo.h"
#include "menu_text.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <aurora/imgui.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "setup_menu_fonts.inc"

namespace setup_menu {
namespace {
constexpr ImU32 kWhite = IM_COL32(238, 238, 230, 255);
constexpr ImU32 kGrey = IM_COL32(150, 150, 145, 255);
constexpr ImU32 kRed = IM_COL32(176, 8, 8, 255);
constexpr ImU32 kYellow = IM_COL32(247, 190, 22, 255);
constexpr float kTextSize = 16.0f;
constexpr float kTilt = -0.075f;

ImFont* g_text = nullptr;
ImFont* g_heading = nullptr;
ImGuiStyle g_savedStyle;

struct Logo {
    ImTextureID texture{};
    float aspect = 1.0f;
};

const Logo& DiscTitleLogo() {
    static const Logo logo = [] {
        Logo result;
        const auto root = RuntimeConfigFile::ResolvedDvdRoot();
        std::ifstream file(root / "files" / "opening.bnr", std::ios::binary);
        const auto image = DiscLogo::FromBanner({std::istreambuf_iterator<char>(file), {}});
        if (!image) {
            RT_LOG(RT_TAG_RUNTIME) << "setup menu: no title logo in files/opening.bnr, showing the name as text" << std::endl;
            return result;
        }
        result.texture = aurora_imgui_add_texture(image->width, image->height, image->rgba.data());
        result.aspect = static_cast<float>(image->width) / static_cast<float>(image->height);
        return result;
    }();
    return logo;
}

ImVec2 Turned(ImVec2 center, float x, float y) {
    const float c = std::cos(kTilt), s = std::sin(kTilt);
    return {center.x + x * c - y * s, center.y + x * s + y * c};
}

void DrawBackdrop(ImDrawList* list, ImVec2 pos, ImVec2 size, float logoY = 0.195f, int darkness = 236) {
    list->AddRectFilled(pos, {pos.x + size.x, pos.y + size.y}, IM_COL32(0, 0, 0, darkness));
    const Logo& logo = DiscTitleLogo();
    const ImVec2 center{pos.x + size.x * 0.5f, pos.y + size.y * logoY};
    if (logo.texture == ImTextureID{}) {
        const float height = size.y * 0.2f;
        const ImVec2 text = g_heading->CalcTextSizeA(height, FLT_MAX, 0.0f, "MADWORLD");
        list->AddText(g_heading, height, {center.x - text.x * 0.5f, center.y - text.y * 0.5f}, kWhite, "MADWORLD");
        return;
    }
    const float halfWidth = size.x * 0.49f, halfHeight = halfWidth / logo.aspect;
    list->AddImageQuad(logo.texture, Turned(center, -halfWidth, -halfHeight), Turned(center, halfWidth, -halfHeight),
                       Turned(center, halfWidth, halfHeight), Turned(center, -halfWidth, halfHeight));
}

// One line of the section list. Returns true when it was activated; "focused" reports the cursor.
bool Entry(const char* title, bool selected, ImVec2 size, bool& focused) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    // The slanted frame below is the cursor; ImGui would add a square one around it.
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    const bool pressed = ImGui::InvisibleButton(title, size, ImGuiButtonFlags_EnableNav);
    ImGui::PopStyleColor();
    const bool hovered = ImGui::IsItemHovered();
    focused = ImGui::IsItemFocused();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const bool cursor = hovered || (focused && ImGui::GetIO().NavVisible);
    const float slant = size.y * 0.28f;
    if (selected || cursor) {
        list->AddQuadFilled({at.x + slant, at.y}, {at.x + size.x, at.y}, {at.x + size.x - slant, at.y + size.y},
                            {at.x, at.y + size.y}, selected ? kRed : IM_COL32(60, 60, 58, 255));
    }
    if (cursor) {
        list->AddQuad({at.x + slant, at.y}, {at.x + size.x, at.y}, {at.x + size.x - slant, at.y + size.y},
                      {at.x, at.y + size.y}, kYellow, 2.0f);
    }
    const float height = size.y * 0.74f;
    list->AddText(g_heading, height, {at.x + size.y * 0.5f, at.y + (size.y - height) * 0.5f},
                  selected || cursor ? IM_COL32_WHITE : kGrey, title);
    return pressed;
}
} // namespace

void LoadFonts() {
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    // Stays the default: the FPS display and the other overlays keep their look.
    atlas->AddFontDefault();
    static constexpr ImWchar kRanges[] = {0x20, 0xFF, 0x2013, 0x2014, 0x2026, 0x2026, 0};
    // Drawn larger than used, so the text stays sharp on big windows.
    g_text = atlas->AddFontFromMemoryCompressedTTF(RobotoRegular_compressed_data, RobotoRegular_compressed_size, 30.0f, nullptr, kRanges);
    g_heading = atlas->AddFontFromMemoryCompressedTTF(RobotoBoldItalic_compressed_data, RobotoBoldItalic_compressed_size, 60.0f, nullptr, kRanges);
}

Theme::Theme() {
    ImGuiIO& io = ImGui::GetIO();
    g_savedStyle = ImGui::GetStyle();
    m_fontScale = io.FontGlobalScale;
    const float scale = std::clamp(std::min(io.DisplaySize.y / 600.0f, io.DisplaySize.x / 1000.0f), 0.85f, 6.0f);
    ImGuiStyle& style = ImGui::GetStyle();
    style.FramePadding = {8, 4};
    style.ItemSpacing = {10, 7};
    style.WindowPadding = {16, 14};
    style.FrameBorderSize = 1;
    style.ScrollbarSize = 12;
    style.GrabMinSize = 14;
    style.WindowRounding = style.FrameRounding = style.PopupRounding = style.GrabRounding = style.ScrollbarRounding = 0;
    style.ScaleAllSizes(scale);
    const auto set = [&](ImGuiCol index, ImU32 color) { style.Colors[index] = ImGui::ColorConvertU32ToFloat4(color); };
    set(ImGuiCol_Text, kWhite);
    set(ImGuiCol_TextDisabled, kGrey);
    set(ImGuiCol_WindowBg, IM_COL32(8, 8, 8, 250));
    set(ImGuiCol_PopupBg, IM_COL32(8, 8, 8, 250));
    set(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 216));
    set(ImGuiCol_Border, kWhite);
    set(ImGuiCol_FrameBg, IM_COL32(26, 26, 25, 255));
    set(ImGuiCol_FrameBgHovered, IM_COL32(58, 58, 56, 255));
    set(ImGuiCol_FrameBgActive, IM_COL32(84, 84, 80, 255));
    for (const ImGuiCol index : {ImGuiCol_Button, ImGuiCol_Header, ImGuiCol_TitleBgActive}) set(index, IM_COL32(110, 6, 6, 255));
    for (const ImGuiCol index : {ImGuiCol_ButtonHovered, ImGuiCol_HeaderHovered, ImGuiCol_SliderGrab}) set(index, kRed);
    for (const ImGuiCol index : {ImGuiCol_ButtonActive, ImGuiCol_HeaderActive, ImGuiCol_SliderGrabActive}) set(index, IM_COL32(220, 20, 20, 255));
    set(ImGuiCol_CheckMark, kYellow);
    set(ImGuiCol_NavCursor, kYellow);
    set(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 170));
    set(ImGuiCol_Separator, IM_COL32(90, 90, 86, 255));
    set(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
    set(ImGuiCol_ScrollbarGrab, kGrey);
    // Every size in the settings pages is a multiple of FontGlobalScale.
    io.FontGlobalScale = scale;
    g_text->Scale = kTextSize / g_text->FontSize;
    ImGui::PushFont(g_text);
}

Theme::~Theme() {
    ImGui::GetIO().FontGlobalScale = m_fontScale;
    ImGui::PopFont();
    ImGui::GetStyle() = g_savedStyle;
}

static bool s_gamepadLastUsed = false;

bool GamepadLastUsed() { return s_gamepadLastUsed; }

Action Draw(std::span<const Page> pages, int& page, bool justOpened) {
    for (int key = ImGuiKey_GamepadStart; key <= ImGuiKey_GamepadRStickDown; ++key) {
        if (ImGui::IsKeyDown(static_cast<ImGuiKey>(key))) s_gamepadLastUsed = true;
    }
    const ImGuiIO& input = ImGui::GetIO();
    for (int key = ImGuiKey_Tab; key < ImGuiKey_GamepadStart; ++key) {
        if (ImGui::IsKeyDown(static_cast<ImGuiKey>(key))) s_gamepadLastUsed = false;
    }
    if (input.MouseDelta.x != 0 || input.MouseDelta.y != 0 || ImGui::IsAnyMouseDown()) s_gamepadLastUsed = false;

    Action action = Action::None;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 size = viewport->Size;
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("Setup", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(2);
    if (justOpened) ImGui::SetWindowFocus();
    ImDrawList* list = ImGui::GetWindowDrawList();
    DrawBackdrop(list, viewport->Pos, size);

    const float margin = size.x * 0.045f;
    const float top = size.y * 0.435f, bottom = size.y * 0.93f;
    const int count = static_cast<int>(pages.size());
    page = std::clamp(page, 0, count - 1);
    const ImVec2 entry{size.x * 0.225f, (bottom - top) / static_cast<float>(count + 2)};
    const auto place = [&](int row) { ImGui::SetCursorPos({margin * 0.6f, top + entry.y * static_cast<float>(row)}); };
    const ImVec2 line{entry.x, entry.y * 0.88f};
    bool focused = false, enter = false;
    // ImGui has already used B for this frame (closed a popup, let go of a slider, left the page), so what
    // it means here depends on the frame before.
    static bool s_listHadCursor = false, s_wasBusy = false;
    const bool busy = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) || ImGui::IsAnyItemActive();
    const bool back = !justOpened && !busy && !s_wasBusy && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    s_wasBusy = busy;
    if (back && s_listHadCursor) action = Action::Close;
    // LB and RB turn the pages from anywhere; the cursor goes to the list so it stays visible.
    int turned = 0;
    if (!busy) {
        turned = (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) ? 1 : 0) - (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) ? 1 : 0);
    }
    const bool toList = turned != 0 || (back && !s_listHadCursor);
    if (toList) {
        page = (page + turned + count) % count;
        ImGui::SetWindowFocus();
    }
    place(0);
    bool listFocused = false;
    if (Entry(Tr("RESUME"), false, line, focused)) action = Action::Close;
    listFocused |= focused;
    for (int i = 0; i < count; ++i) {
        place(i + 1);
        if (Entry(Tr(pages[static_cast<size_t>(i)].title), i == page, line, focused) || (!toList && focused && ImGui::GetIO().NavVisible)) page = i;
        enter |= focused && (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickRight, false));
        if ((justOpened || toList) && i == page) {
            ImGui::SetKeyboardFocusHere(-1);
            if (s_gamepadLastUsed) ImGui::SetNavCursorVisible(true);
        }
        listFocused |= focused;
    }
    place(count + 1);
    if (Entry(Tr("QUIT GAME"), false, line, focused)) action = Action::Quit;
    listFocused |= focused;
    s_listHadCursor = listFocused;

    const float left = margin * 0.6f + entry.x + margin * 0.5f;
    ImGui::SetCursorPos({left, top});
    ImGui::PushID(page);
    if (ImGui::BeginChild("page", {size.x - left - margin, bottom - top}, ImGuiChildFlags_Borders)) {
        // Right enters the page and left returns, whatever the rows' heights: ImGui's own search only
        // finds settings that happen to be level with the list entry.
        ImGuiWindow* child = ImGui::GetCurrentWindow();
        if (enter) {
            ImGui::FocusWindow(child);
            ImGui::NavInitWindow(child, true);
            ImGui::SetNavCursorVisible(true);
        } else if (ImGui::IsWindowFocused() && !ImGui::IsAnyItemActive() &&
                   (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickLeft, false))) {
            ImGui::NavMoveRequestCancel();
            ImGui::FocusWindow(child->ParentWindow);
        }
        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.42f);
        ImGui::PushTextWrapPos(0.0f);
        pages[static_cast<size_t>(page)].draw();
        ImGui::PopTextWrapPos();
        ImGui::PopItemWidth();
    }
    ImGui::EndChild();
    ImGui::PopID();

    const char* const kHint = s_gamepadLastUsed
        ? Tr("D-pad: select    A: change    LB / RB: page    B: back")
        : Tr("Arrows or mouse: select    Enter / Space: change    F10: back to the game");
    const float hint = ImGui::GetFontSize() * 0.9f;
    list->AddText(g_text, hint, {viewport->Pos.x + left, viewport->Pos.y + bottom + (size.y - bottom - hint) * 0.5f}, kGrey, kHint);
    ImGui::End();
    return action;
}

void DrawStartScreen() {
    const Theme theme;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    DrawBackdrop(list, viewport->Pos, viewport->Size, 0.36f, 255);
    const char* const kText = Tr("F10: setup menu");
    const float size = std::max(14.0f, viewport->Size.y * 0.03f);
    const float half = g_text->CalcTextSizeA(size, FLT_MAX, 0.0f, kText).x * 0.5f;
    list->AddText(g_text, size, {viewport->Pos.x + viewport->Size.x * 0.5f - half, viewport->Pos.y + viewport->Size.y * 0.74f}, kGrey, kText);
}

void DrawShaderProgress(unsigned done, unsigned total) {
    const Theme theme;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 at = viewport->Pos, size = viewport->Size;
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    DrawBackdrop(list, at, size, 0.36f, 255);
    const float width = size.x * 0.6f, height = size.y * 0.028f, left = at.x + (size.x - width) * 0.5f, top = at.y + size.y * 0.74f;
    const float part = total == 0 ? 1.0f : static_cast<float>(std::min(done, total)) / static_cast<float>(total);
    list->AddRectFilled({left, top}, {left + width * part, top + height}, kRed);
    list->AddRect({left, top}, {left + width, top + height}, kWhite, 0.0f, 0, 2.0f);
    const auto centered = [&](ImFont* font, float textSize, float y, ImU32 color, const char* text) {
        const float half = font->CalcTextSizeA(textSize, FLT_MAX, 0.0f, text).x * 0.5f;
        list->AddText(font, textSize, {at.x + size.x * 0.5f - half, y}, color, text);
    };
    char text[64];
    std::snprintf(text, sizeof(text), Tr("PREPARING SHADERS  %u / %u"), std::min(done, total), total);
    centered(g_heading, size.y * 0.05f, top - size.y * 0.07f, kWhite, text);
    centered(g_text, std::max(14.0f, size.y * 0.026f), top + height * 1.8f, kGrey, Tr("Enter: skip, the rest is built while you play"));
}

} // namespace setup_menu
