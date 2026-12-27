#pragma once

// The game's button prompts, shown with the buttons of the device the player is using.

#include <cstdint>

namespace Prompts {

enum class Style { Automatic, Gamepad, Keyboard, Wii };

Style Chosen();
void Choose(Style style);

// The small A and B stand in menus; the big ones are fight controls, also on the page OPTIONS -> CONTROLS.
enum class Slot : uint8_t { SmallA, SmallB, A, B, C, Z, Plus, Minus, Stick, Cross, CrossUpDown, CrossUp, Remote, Nunchuk };

// In texts a symbol takes the place of the button's name, see hle/text_prompts.cpp. Its size on the font's sheet:
constexpr uint16_t kTextCell = 28;
bool TextsNameTheWii(); // as on the disc

// Before the first texture is loaded.
void Install();

// From the virtual remote's input: what was used just now, and what the pad's buttons are called (SDL_GamepadType).
enum class Scene { Menu, OnFoot, Riding };
void Used(bool gamepad, bool keyboard, int gamepadType, Scene scene);
bool GamepadInUse(); // rather than keyboard and mouse
// A real Wii Remote plays: the game's own symbols are right.
void UsedWiiRemote();

} // namespace Prompts
