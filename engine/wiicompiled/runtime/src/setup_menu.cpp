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
#include <string>

#include "setup_menu_fonts.inc"

namespace setup_menu {
namespace {
constexpr ImU32 kWhite = IM_COL32(238, 238, 230, 255);
constexpr ImU32 kGrey = IM_COL32(150, 150, 145, 255);
constexpr ImU32 kRed = IM_COL32(176, 8, 8, 255);
constexpr ImU32 kYellow = IM_COL32(247, 190, 22, 255);
constexpr float kTextSize = 17.0f;
constexpr float kTilt = -0.075f;

ImFont* g_text = nullptr;
ImFont* g_heading = nullptr;
ImGuiStyle g_savedStyle;
bool s_gamepadLastUsed = false;
bool s_mouseLastUsed = false; // only one thing is marked: what the mouse is on, or the cursor of keys and gamepad

void UpdateLastDevice() {
    const ImGuiIO& input = ImGui::GetIO();
    for (int key = ImGuiKey_GamepadStart; key <= ImGuiKey_GamepadRStickDown; ++key) {
        if (ImGui::IsKeyDown(static_cast<ImGuiKey>(key))) { s_gamepadLastUsed = true; s_mouseLastUsed = false; }
    }
    for (int key = ImGuiKey_Tab; key < ImGuiKey_GamepadStart; ++key) {
        if (ImGui::IsKeyDown(static_cast<ImGuiKey>(key))) s_gamepadLastUsed = s_mouseLastUsed = false;
    }
    if (input.MouseDelta.x != 0 || input.MouseDelta.y != 0 || ImGui::IsAnyMouseDown()) {
        s_gamepadLastUsed = false;
        s_mouseLastUsed = true;
    }
}

struct Logo {
    ImTextureID texture{};
    float aspect = 1.0f;
};

const Logo& DiscTitleLogo() {
    static const Logo logo = [] {
        Logo result;
        const auto root = RuntimeConfigFile::ResolvedDvdRoot();
        std::ifstream file(root / "files" / "opening.bnr", std::ios::binary);
        auto image = DiscLogo::FromBanner({std::istreambuf_iterator<char>(file), {}});
        if (!image) {
            RT_LOG(RT_TAG_RUNTIME) << "setup menu: no title logo in files/opening.bnr, showing the name as text" << std::endl;
            return result;
        }
        // Black becomes see-through, otherwise the logo sits in a black box.
        for (size_t i = 0; i + 3 < image->rgba.size(); i += 4) {
            uint8_t* p = &image->rgba[i];
            const int light = std::max({p[0], p[1], p[2]});
            const int alpha = std::min(255, light * 2);
            if (alpha != 0) for (int c = 0; c < 3; ++c) p[c] = static_cast<uint8_t>(std::min(255, p[c] * 255 / alpha));
            p[3] = static_cast<uint8_t>(alpha * p[3] / 255);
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

void Slanted(ImDrawList* list, ImVec2 min, ImVec2 max, ImU32 color) {
    const float slant = (max.y - min.y) * 0.28f;
    list->AddQuadFilled({min.x + slant, min.y}, {max.x, min.y}, {max.x - slant, max.y}, {min.x, max.y}, color);
}

// Comic print dots that grow towards the lower left corner.
void DrawDots(ImDrawList* list, ImVec2 pos, ImVec2 size, float wide) {
    const float step = size.y / 34.0f, reach = size.y * 0.95f;
    for (int row = 0; static_cast<float>(row) * step < reach; ++row) {
        for (int column = 0; static_cast<float>(column) * step < reach * wide; ++column) {
            const float x = (static_cast<float>(column) + (row % 2 != 0 ? 0.5f : 0.0f)) * step, y = static_cast<float>(row) * step;
            const float strength = 1.0f - (x / wide + y) / reach;
            if (strength > 0.04f) list->AddCircleFilled({pos.x + x, pos.y + size.y - y}, step * 0.62f * strength, IM_COL32(92, 6, 6, 255), 14);
        }
    }
}

// The logo is centred on "at" (parts of the area) and "logoWidth" pixels wide.
void DrawBackdrop(ImDrawList* list, ImVec2 pos, ImVec2 size, ImVec2 center, float logoWidth, float dotsWide = 1.4f, int darkness = 255) {
    list->AddRectFilled(pos, {pos.x + size.x, pos.y + size.y}, IM_COL32(0, 0, 0, darkness));
    DrawDots(list, pos, size, dotsWide);
    const Logo& logo = DiscTitleLogo();
    if (logo.texture == ImTextureID{}) {
        const float height = logoWidth * 0.22f;
        const ImVec2 text = g_heading->CalcTextSizeA(height, FLT_MAX, 0.0f, "MADWORLD");
        list->AddText(g_heading, height, {center.x - text.x * 0.5f, center.y - text.y * 0.5f}, kWhite, "MADWORLD");
        return;
    }
    const float halfWidth = logoWidth * 0.5f, halfHeight = halfWidth / logo.aspect;
    list->AddImageQuad(logo.texture, Turned(center, -halfWidth, -halfHeight), Turned(center, halfWidth, -halfHeight),
                       Turned(center, halfWidth, halfHeight), Turned(center, -halfWidth, halfHeight));
}

// Very wide screens keep the menu together in the middle.
float ContentWidth(ImVec2 size) { return std::min(size.x, size.y * 1.9f); }

void DrawFullLogo(ImDrawList* list, const ImGuiViewport* viewport) {
    const ImVec2 at = viewport->Pos, size = viewport->Size;
    DrawBackdrop(list, at, size, {at.x + size.x * 0.5f, at.y + size.y * 0.33f}, ContentWidth(size) * 0.86f);
}

struct Row {
    ImVec2 at;
    float width, height;
    float control; // where the control starts
};

// Reserves nothing yet: paints the line and its name, the caller adds the control.
Row BeginRow(const char* label, ImGuiID id, float controlPart) {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    const Row row{ImGui::GetCursorScreenPos(), ImGui::GetContentRegionAvail().x, ImGui::GetFrameHeight(),
                  ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x * (1.0f - controlPart)};
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float edge = ImGui::GetStyle().FramePadding.x;
    const ImVec2 min{row.at.x - edge, row.at.y}, max{row.at.x + row.width + edge, row.at.y + row.height};
    const bool cursor = !s_mouseLastUsed && g.NavId == id && g.NavCursorVisible;
    const bool usable = (g.CurrentItemFlags & ImGuiItemFlags_Disabled) == 0;
    if (usable && (cursor || g.ActiveId == id || (s_mouseLastUsed && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(min, max)))) {
        list->AddRectFilled(min, max, IM_COL32(56, 56, 54, 255));
        if (cursor) list->AddRectFilled(min, {min.x + edge * 0.4f, max.y}, kYellow);
    }
    const char* end = ImGui::FindRenderedTextEnd(label);
    const float textY = row.at.y + (row.height - ImGui::GetFontSize()) * 0.5f;
    list->PushClipRect(min, {controlPart > 0 ? row.control - edge : max.x, max.y}, true);
    list->AddText({row.at.x, textY}, ImGui::GetColorU32(ImGuiCol_Text), label, end);
    list->PopClipRect();
    return row;
}

// The control draws itself: ImGui supplies only the behaviour.
void HideFrame(ImGuiStyle& style) {
    style.FrameBorderSize = 0;
    for (const ImGuiCol index : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive, ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive, ImGuiCol_NavCursor})
        style.Colors[index] = {};
}

template <typename T>
bool SliderRow(const char* label, T* value, T low, T high, const char* format, ImGuiSliderFlags flags, ImGuiDataType type) {
    const std::string hidden = std::string("##") + label;
    const ImGuiID id = ImGui::GetID(hidden.c_str());
    const Row row = BeginRow(label, id, 0.44f);
    const float valueWidth = ImGui::GetFontSize() * 3.4f, right = row.at.x + row.width;
    const bool typing = ImGui::TempInputIsActive(id);
    ImGui::SetCursorScreenPos({row.control, row.at.y});
    ImGui::SetNextItemWidth(right - valueWidth - row.control);
    const ImGuiStyle saved = ImGui::GetStyle();
    ImGuiStyle& style = ImGui::GetStyle();
    if (!typing) {
        HideFrame(style);
        style.Colors[ImGuiCol_Text] = {};
    }
    const bool changed = ImGui::SliderScalar(hidden.c_str(), type, value, &low, &high, format, flags);
    style = saved;
    if (typing) return changed;
    const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
    // The same usable length as ImGui's own handle, so the handle stays under the mouse.
    float grab = style.GrabMinSize;
    if (type == ImGuiDataType_S32) grab = std::max(grab, (max.x - min.x - 4.0f) / static_cast<float>(high - low + 1));
    const float from = min.x + 2.0f + grab * 0.5f, to = max.x - 2.0f - grab * 0.5f;
    const float part = std::clamp(static_cast<float>(*value - low) / static_cast<float>(high - low), 0.0f, 1.0f);
    const float x = from + (to - from) * part, y = (min.y + max.y) * 0.5f, thin = row.height * 0.09f;
    ImDrawList* list = ImGui::GetWindowDrawList();
    const auto color = [](ImU32 c) { return ImGui::GetColorU32(c); };
    list->AddRectFilled({from, y - thin}, {to, y + thin}, color(IM_COL32(92, 92, 88, 255)));
    list->AddRectFilled({from, y - thin}, {x, y + thin}, color(IM_COL32(204, 14, 14, 255)));
    const float half = row.height * 0.3f, wide = row.height * 0.27f;
    Slanted(list, {x - wide, y - half}, {x + wide, y + half}, color(ImGui::IsItemActive() ? kYellow : IM_COL32_WHITE));
    char text[32];
    std::snprintf(text, sizeof(text), format, *value);
    list->AddText({right - ImGui::CalcTextSize(text).x, row.at.y + (row.height - ImGui::GetFontSize()) * 0.5f}, ImGui::GetColorU32(ImGuiCol_Text), text);
    return changed;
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
    const bool cursor = s_mouseLastUsed ? hovered : focused && ImGui::GetIO().NavVisible;
    const float slant = size.y * 0.28f;
    if (selected || cursor) Slanted(list, at, {at.x + size.x, at.y + size.y}, selected ? kRed : IM_COL32(60, 60, 58, 255));
    if (cursor) {
        list->AddQuad({at.x + slant, at.y}, {at.x + size.x, at.y}, {at.x + size.x - slant, at.y + size.y},
                      {at.x, at.y + size.y}, kYellow, std::max(2.0f, size.y * 0.04f));
    }
    const float height = size.y * 0.74f;
    list->AddText(g_heading, height, {at.x + size.y * 0.5f, at.y + (size.y - height) * 0.5f},
                  selected || cursor ? IM_COL32_WHITE : IM_COL32(190, 190, 184, 255), title);
    return pressed;
}
} // namespace

void Section(const char* title) {
    const float size = ImGui::GetFontSize() * 1.45f;
    if (ImGui::GetCursorPosY() > ImGui::GetStyle().WindowPadding.y + 1.0f) ImGui::Dummy({0, size * 0.35f});
    ImGui::PushFont(g_heading);
    ImGui::SetWindowFontScale(size / ImGui::GetFontSize());
    ImGui::TextUnformatted(title);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopFont();
}

bool Toggle(const char* label, bool* value) {
    const ImGuiID id = ImGui::GetID(label);
    const Row row = BeginRow(label, id, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    const bool pressed = ImGui::InvisibleButton(label, {row.width, row.height}, ImGuiButtonFlags_EnableNav);
    ImGui::PopStyleColor();
    if (pressed) *value = !*value;
    const float target = *value ? 1.0f : 0.0f;
    float& on = *ImGui::GetStateStorage()->GetFloatRef(id, target);
    on += std::clamp(target - on, -ImGui::GetIO().DeltaTime * 9.0f, ImGui::GetIO().DeltaTime * 9.0f);
    const float high = row.height * 0.64f, wide = high * 2.2f, gap = high * 0.14f;
    const ImVec2 min{row.at.x + row.width - wide, row.at.y + (row.height - high) * 0.5f};
    ImDrawList* list = ImGui::GetWindowDrawList();
    Slanted(list, min, {min.x + wide, min.y + high}, ImGui::GetColorU32(ImLerp(ImVec4(0.33f, 0.33f, 0.32f, 1), ImVec4(0.78f, 0.04f, 0.04f, 1), on)));
    const float knob = wide * 0.5f, x = min.x + gap + (wide - knob - gap * 2) * on;
    Slanted(list, {x, min.y + gap}, {x + knob, min.y + high - gap}, ImGui::GetColorU32(ImLerp(ImVec4(0.66f, 0.66f, 0.64f, 1), ImVec4(1, 1, 1, 1), on)));
    return pressed;
}

bool Slider(const char* label, int* value, int low, int high, const char* format, ImGuiSliderFlags flags) {
    return SliderRow(label, value, low, high, format, flags, ImGuiDataType_S32);
}

bool Slider(const char* label, float* value, float low, float high, const char* format, ImGuiSliderFlags flags) {
    return SliderRow(label, value, low, high, format, flags, ImGuiDataType_Float);
}

bool BeginChoice(const char* label, const char* shown) {
    const std::string hidden = std::string("##") + label;
    const Row row = BeginRow(label, ImGui::GetID(hidden.c_str()), 0.44f);
    const float right = row.at.x + row.width, arrow = row.height * 0.15f;
    ImDrawList* list = ImGui::GetWindowDrawList();
    Slanted(list, {row.control, row.at.y + row.height * 0.06f}, {right, row.at.y + row.height * 0.94f}, ImGui::GetColorU32(IM_COL32(74, 74, 71, 255)));
    const ImVec2 tip{right - row.height * 0.75f, row.at.y + row.height * 0.5f + arrow * 0.5f};
    const ImVec2 points[]{{tip.x - arrow, tip.y - arrow}, tip, {tip.x + arrow, tip.y - arrow}};
    list->AddPolyline(points, 3, ImGui::GetColorU32(ImGuiCol_Text), 0, std::max(1.5f, row.height * 0.07f));
    ImGui::SetCursorScreenPos({row.control, row.at.y});
    ImGui::SetNextItemWidth(right - row.control);
    // Set and put back by hand: when the list is open, ImGui is already inside its window here.
    const ImGuiStyle saved = ImGui::GetStyle();
    ImGuiStyle& style = ImGui::GetStyle();
    HideFrame(style);
    style.FramePadding.x = row.height * 0.6f;
    const bool open = ImGui::BeginCombo(hidden.c_str(), shown, ImGuiComboFlags_NoArrowButton | ImGuiComboFlags_HeightLarge);
    style = saved;
    return open;
}

bool Button(const char* label, const char* caption) {
    const std::string name = std::string(caption) + "##" + label;
    const Row row = BeginRow(label, ImGui::GetID(name.c_str()), 0.44f);
    ImGui::SetCursorScreenPos({row.control, row.at.y});
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS); // the line is marked already
    const bool pressed = ImGui::Button(name.c_str(), {row.at.x + row.width - row.control, row.height});
    ImGui::PopStyleColor();
    return pressed;
}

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
    set(ImGuiCol_ChildBg, 0);
    set(ImGuiCol_Border, kWhite);
    set(ImGuiCol_TableHeaderBg, 0);
    set(ImGuiCol_TableBorderLight, IM_COL32(58, 58, 56, 255));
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
    // Holding X would switch windows, which a full-screen menu has no use for; ImGui also trips over it
    // when a key of the keyboard follows.
    ImGuiContext& g = *ImGui::GetCurrentContext();
    g.NavWindowingTarget = nullptr;
    g.NavWindowingToggleLayer = false;
    ImGui::GetIO().FontGlobalScale = m_fontScale;
    ImGui::PopFont();
    ImGui::GetStyle() = g_savedStyle;
}

bool GamepadLastUsed() { return s_gamepadLastUsed; }

Action Draw(std::span<const Page> pages, int& page, bool justOpened, bool inGame) {
    UpdateLastDevice();
    // Otherwise Enter would act on an entry that is not marked.
    if (s_mouseLastUsed && !justOpened) ImGui::SetNavCursorVisible(false);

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
    const float content = ContentWidth(size), side = (size.x - content) * 0.5f, margin = content * 0.03f;
    const float left = side + content * 0.325f;
    DrawBackdrop(list, viewport->Pos, size, {viewport->Pos.x + side + content * 0.163f, viewport->Pos.y + size.y * 0.16f}, content * 0.29f, (left - side * 0.5f) / size.y, 232);

    const float top = size.y * 0.30f, bottom = size.y * 0.92f;
    const int count = static_cast<int>(pages.size());
    page = std::clamp(page, 0, count - 1);
    const ImVec2 entry{content * 0.27f, std::min((bottom - top) / static_cast<float>(count + 2), size.y * 0.088f)};
    const auto place = [&](int row) { ImGui::SetCursorPos({side + margin, top + entry.y * static_cast<float>(row)}); };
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
    if (Entry(inGame ? Tr("RESUME") : Tr("BACK"), false, line, focused)) action = Action::Close;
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
    if (inGame) {
        if (Entry(Tr("QUIT GAME"), false, line, focused)) action = Action::Quit;
        listFocused |= focused;
    }
    s_listHadCursor = listFocused;

    const float right = side + content - margin, panelTop = size.y * 0.06f, title = size.y * 0.062f, inset = ImGui::GetStyle().WindowPadding.x;
    const ImVec2 origin = viewport->Pos;
    list->AddRectFilled({origin.x + left, origin.y + panelTop}, {origin.x + right, origin.y + bottom}, IM_COL32(24, 24, 23, 244));
    list->AddText(g_heading, title, {origin.x + left + inset * 1.5f, origin.y + panelTop + title * 0.32f}, IM_COL32_WHITE, Tr(pages[static_cast<size_t>(page)].title));
    ImGui::SetCursorPos({left + inset * 0.5f, panelTop + title * 1.5f});
    ImGui::PushID(page);
    if (ImGui::BeginChild("page", {right - left - inset, bottom - panelTop - title * 1.5f - inset * 0.5f}, ImGuiChildFlags_AlwaysUseWindowPadding)) {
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
        ImGui::PushTextWrapPos(0.0f);
        pages[static_cast<size_t>(page)].draw();
        ImGui::PopTextWrapPos();
    }
    ImGui::EndChild();
    ImGui::PopID();

    const char* const kHint = s_gamepadLastUsed
        ? Tr("D-pad: select    A: change    LB / RB: page    B: back")
        : Tr("Arrows or mouse: select    Enter / Space: change    F10: back");
    const float hint = ImGui::GetFontSize() * 0.9f;
    list->AddText(g_text, hint, {viewport->Pos.x + left + inset * 1.5f, viewport->Pos.y + bottom + (size.y - bottom - hint) * 0.5f}, kGrey, kHint);
    ImGui::End();
    return action;
}

StartAction DrawStartMenu(bool justOpened, unsigned waiting) {
    struct Choice { const char* title; StartAction action; };
    static int s_choice = 0;
    const Choice choices[]{{Tr("PLAY"), StartAction::Play}, {Tr("SETTINGS"), StartAction::Settings},
                           {Tr("GAME FILES"), StartAction::Files}, {Tr("QUIT"), StartAction::Quit}};
    StartAction action = StartAction::None;
    UpdateLastDevice();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 size = viewport->Size;
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("Start", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar(2);
    if (justOpened) ImGui::SetWindowFocus();
    ImDrawList* list = ImGui::GetWindowDrawList();
    DrawFullLogo(list, viewport);
    const ImVec2 entry{ContentWidth(size) * 0.3f, size.y * 0.088f};
    const int before = s_choice;
    for (int i = 0; i < static_cast<int>(std::size(choices)); ++i) {
        ImGui::SetCursorPos({(size.x - entry.x) * 0.5f, size.y * 0.53f + entry.y * 1.1f * static_cast<float>(i)});
        bool focused = false;
        if (Entry(choices[i].title, i == before, entry, focused)) action = choices[i].action;
        if (s_mouseLastUsed && ImGui::IsItemHovered()) {
            s_choice = i;
            // Keys carry on from the entry under the mouse.
            if (!focused) ImGui::FocusItem();
            ImGui::SetNavCursorVisible(true);
        } else if (!s_mouseLastUsed && focused && ImGui::GetIO().NavVisible) {
            s_choice = i;
        }
        if (justOpened && i == before) {
            ImGui::SetKeyboardFocusHere(-1);
            ImGui::SetNavCursorVisible(true);
        }
    }
    if (waiting != 0) {
        char text[64];
        std::snprintf(text, sizeof(text), Tr("Preparing shaders in the background: %u left"), waiting);
        const float half = ImGui::CalcTextSize(text).x * 0.5f;
        list->AddText({viewport->Pos.x + size.x * 0.5f - half, viewport->Pos.y + size.y * 0.93f}, kGrey, text);
    }
    ImGui::End();
    return action;
}

void DrawStartScreen() {
    const Theme theme;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    DrawFullLogo(list, viewport);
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
    DrawFullLogo(list, viewport);
    const float width = size.x * 0.6f, height = size.y * 0.012f, left = at.x + (size.x - width) * 0.5f, top = at.y + size.y * 0.74f;
    const float part = total == 0 ? 1.0f : static_cast<float>(std::min(done, total)) / static_cast<float>(total);
    list->AddRectFilled({left, top}, {left + width, top + height}, IM_COL32(74, 74, 71, 255));
    list->AddRectFilled({left, top}, {left + width * part, top + height}, IM_COL32(204, 14, 14, 255));
    const auto centered = [&](ImFont* font, float textSize, float y, ImU32 color, const char* text) {
        const float half = font->CalcTextSizeA(textSize, FLT_MAX, 0.0f, text).x * 0.5f;
        list->AddText(font, textSize, {at.x + size.x * 0.5f - half, y}, color, text);
    };
    char text[64];
    std::snprintf(text, sizeof(text), Tr("PREPARING SHADERS  %u / %u"), std::min(done, total), total);
    centered(g_heading, size.y * 0.05f, top - size.y * 0.07f, kWhite, text);
    centered(g_text, std::max(14.0f, size.y * 0.026f), top + size.y * 0.035f, kGrey, Tr("Enter: skip, the rest is built while you play"));
}

} // namespace setup_menu
