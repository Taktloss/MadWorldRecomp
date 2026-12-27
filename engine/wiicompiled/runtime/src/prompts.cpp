// Which symbol stands for which button, and when the game's sprite sheets have to be drawn again.

#include "prompts.h"

#include "controls.h"
#include "menu_text.h"
#include "prompt_glyphs.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <aurora/gfx.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <string>
#include <vector>

namespace Prompts {
namespace {

struct Sprite {
    uint64_t sheet;
    Slot slot;
    uint16_t x, y, width, height;
};
constexpr Sprite kSprites[] = {
#include "prompt_sprites.inc"
};
// Free places on the sheets of the text fonts.
constexpr Sprite kTextCells[] = {
#define TEXT_PROMPT_CELL(sheet, slot, x, y) {sheet, Slot::slot, x, y, kTextCell, kTextCell},
#include "text_prompts.inc"
#undef TEXT_PROMPT_CELL
};

constexpr std::array<const char*, 4> kStyleNames = {"auto", "gamepad", "keyboard", "wii"};

std::atomic<int> g_style{-1};
std::atomic<Style> g_device{Style::Keyboard}; // never Automatic
std::atomic<Scene> g_scene{Scene::Menu};
std::atomic<uint32_t> g_seenBindings{0};

Style Shown() {
    const Style chosen = Chosen();
    return chosen == Style::Automatic ? g_device.load() : chosen;
}

std::string Symbol(Slot slot, Controls::Device device) {
    using namespace Controls;
    const bool pad = device == Device::Gamepad;
    const auto one = [&](uint32_t control) { return PromptSymbol(device, control); };
    const auto four = [&](std::array<uint32_t, 4> controls) {
        std::string keys = "keys:";
        for (const uint32_t control : controls) {
            const std::string symbol = one(control);
            if (!symbol.starts_with("key:")) return std::string{};
            keys += (keys.size() > 5 ? "," : "") + symbol.substr(4);
        }
        return keys;
    };
    const auto swing = [&]() -> std::string {
        if (pad) return "stick:R";
        return MouseEnabled() ? "mouse:move" : four({kSwingUp, kSwingLeft, kSwingDown, kSwingRight});
    };
    const Scene scene = g_scene;
    if (scene == Scene::Menu) {
        // The inputs that mean the same in every layout, see MenuControls.
        if (pad && slot == Slot::SmallA) return PadButtonSymbol(true);
        if (pad && slot == Slot::SmallB) return PadButtonSymbol(false);
        if (!pad && slot == Slot::CrossUpDown) return "pair:<up>,<down>";
        if (!pad && slot == Slot::CrossUp) return "key:<up>";
    }
    switch (slot) {
    case Slot::SmallA:
    case Slot::A: return one(RemoteButton::A);
    case Slot::SmallB:
    case Slot::B: return one(RemoteButton::B);
    case Slot::C: return one(kC);
    case Slot::Z: return one(kZ);
    case Slot::Plus: return one(RemoteButton::Plus);
    case Slot::Minus: return one(RemoteButton::Minus);
    case Slot::Stick: return pad ? "stick:L" : four({kStickUp, kStickLeft, kStickDown, kStickRight});
    case Slot::Cross: return pad ? "pad:dp" : four({RemoteButton::Up, RemoteButton::Left, RemoteButton::Down, RemoteButton::Right});
    case Slot::CrossUpDown: return pad ? "pad:dpud" : one(RemoteButton::Up);
    case Slot::CrossUp: return one(RemoteButton::Up);
    case Slot::Remote: return swing();
    case Slot::Nunchuk: return scene == Scene::Riding ? swing() : one(kNunchukShake); // on the motorbike it is the swing to the left
    }
    return {};
}

// For a text that started with symbols and is still there when the Wii's names are wanted again, or if nothing is bound.
std::string WiiSymbol(Slot slot) {
    switch (slot) {
    case Slot::A: return "pad:A";
    case Slot::B: return "pad:B";
    case Slot::C: return "pad:C";
    case Slot::Z: return "pad:Z";
    case Slot::Cross: return "pad:dp";
    case Slot::CrossUp: return "pad:dpu";
    case Slot::Nunchuk: return "key:NUN";
    default: return "key:WII";
    }
}

// Called by Aurora on the thread that records frames.
uint32_t Patches(uint64_t hash, uint32_t factor, AuroraTexturePatch* patches, uint32_t capacity) {
    const bool counting = factor == 0;
    const Style style = Shown();
    static std::vector<Picture> pictures; // valid until the next call
    if (!counting) pictures.clear();
    uint32_t count = 0;
    for (const Sprite& sprite : kSprites) {
        if (sprite.sheet != hash) continue;
        if (counting) {
            // The sheet stays known while the Wii's symbols are shown, or it could not come back.
            if (patches == nullptr || style != Style::Wii) ++count;
            continue;
        }
        if (style == Style::Wii || count == capacity) break;
        const std::string symbol = Symbol(sprite.slot, style == Style::Gamepad ? Controls::Device::Gamepad : Controls::Device::Keyboard);
        if (symbol.empty()) continue; // nothing bound: keep the game's own symbol
        pictures.push_back(DrawSymbol(symbol, sprite.width * static_cast<int>(factor), sprite.height * static_cast<int>(factor)));
        patches[count++] = {sprite.x, sprite.y, sprite.width, sprite.height, nullptr};
    }
    for (const Sprite& cell : kTextCells) {
        if (cell.sheet != hash) continue;
        if (!counting) {
            if (count == capacity) break;
            std::string symbol;
            if (style != Style::Wii) symbol = Symbol(cell.slot, style == Style::Gamepad ? Controls::Device::Gamepad : Controls::Device::Keyboard);
            if (symbol.empty()) symbol = WiiSymbol(cell.slot);
            pictures.push_back(DrawSymbol(symbol, cell.width * static_cast<int>(factor), cell.height * static_cast<int>(factor)));
            patches[count] = {cell.x, cell.y, cell.width, cell.height, nullptr};
        }
        ++count;
    }
    if (!counting) {
        for (uint32_t i = 0; i < count; ++i) patches[i].rgba = pictures[i].rgba.data();
        if (count != 0) RT_LOGF(RT_TAG_HLE, "button prompts: %u symbols for %s\n", count, kStyleNames[static_cast<size_t>(style)]);
    }
    return count;
}

} // namespace

Style Chosen() {
    int style = g_style.load();
    if (style < 0) {
        const std::string saved = RuntimeConfigFile::Control("prompts").value_or("auto");
        const auto found = std::find(kStyleNames.begin(), kStyleNames.end(), saved);
        style = found == kStyleNames.end() ? 0 : static_cast<int>(found - kStyleNames.begin());
        g_style = style;
    }
    return static_cast<Style>(style);
}

void Choose(Style style) {
    g_style = static_cast<int>(style);
    RuntimeConfigFile::SetControl("prompts", kStyleNames[static_cast<size_t>(style)]);
    aurora_refresh_texture_patches();
}

bool TextsNameTheWii() { return Shown() == Style::Wii; }

void Install() { aurora_set_texture_patch_callback(Patches); }

void Used(bool gamepad, bool keyboard, int gamepadType, Scene scene) {
    const Style before = g_device;
    Style now = before == Style::Wii ? Style::Keyboard : before;
    static bool touched = false; // until then a connected gamepad counts as the device in use
    if (gamepad != keyboard) now = gamepad ? Style::Gamepad : Style::Keyboard;
    else if (!touched) now = gamepadType != 0 ? Style::Gamepad : Style::Keyboard;
    touched |= gamepad || keyboard;
    bool changed = g_device.exchange(now) != now;
    changed |= g_scene.exchange(scene) != scene;
    changed |= Controls::SetPadType(gamepadType);
    const uint32_t bindings = Controls::BindingChanges();
    changed |= g_seenBindings.exchange(bindings) != bindings;
    if (changed) aurora_refresh_texture_patches();
}

bool GamepadInUse() { return g_device == Style::Gamepad; }

void UsedWiiRemote() {
    if (g_device.exchange(Style::Wii) != Style::Wii) aurora_refresh_texture_patches();
}

} // namespace Prompts
