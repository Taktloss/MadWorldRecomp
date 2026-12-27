#pragma once

// The game's button prompts, shown with the buttons of the device the player is using.

#include <cstdint>

namespace Prompts {

enum class Style { Automatic, Gamepad, Keyboard, Wii };

Style Chosen();
void Choose(Style style);

// Before the first texture is loaded.
void Install();

// From the virtual remote's input: what was used just now, and what the pad's buttons are called (SDL_GamepadType).
enum class Scene { Menu, OnFoot, Riding };
void Used(bool gamepad, bool keyboard, int gamepadType, Scene scene);
// A real Wii Remote plays: the game's own symbols are right.
void UsedWiiRemote();

} // namespace Prompts
