#pragma once

// The player's bindings for gamepad, keyboard and mouse: reading, changing, saving.

#include "control_logic.h"

#include <string>
#include <utility>

struct SDL_Gamepad;
union SDL_Event;

namespace Controls {

enum class Device { Gamepad, Keyboard };

uint32_t HeldGamepad(SDL_Gamepad* pad);
uint32_t HeldKeyboard(); // mouse buttons as well, while the game has the mouse
MenuKeys HeldMenuKeys(SDL_Gamepad* pad);

bool ModernLayout();
void SetModernLayout(bool modern); // drops the changed gamepad bindings
std::string Binding(Device device, size_t action);
void ResetBindings(Device device);

bool MouseEnabled();
void SetMouseEnabled(bool enabled);
float MouseSensitivity();
void SetMouseSensitivity(float value);

// Waits for the next input of the device and binds it. Escape can be bound, so only a click cancels.
void StartCapture(Device device, size_t action);
void CancelCapture();
bool Capturing();
void ClearBinding(Device device, size_t action);

// On the thread that receives SDL events.
void HandleEvent(const SDL_Event& event, bool menuOpen);
void UpdateMouseCapture(bool menuOpen);
std::pair<float, float> TakeMouseMotion();

} // namespace Controls
