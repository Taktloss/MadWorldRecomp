#pragma once

#include <aurora/aurora.h>
#include <aurora/event.h>

namespace settings_overlay {
// Apply persistent controller settings once Aurora has discovered host devices.
void InitializeRuntimeSettings() noexcept;
// Play, settings, quit. Returns when the player starts the game; at once when the option is off. Same
// place in the start sequence as PrecompileShaders, and before it.
void ShowStartMenu() noexcept;
// Build every known shader before the game starts, with a progress screen. Runs its own frames, so
// call it before the GX worker and the guest start. Returns at once when the option is off.
void PrecompileShaders() noexcept;
// Open the setup menu on the given page (0 = first). Any thread.
void RequestSetupPage(int page) noexcept;
// Draw the F10 setup menu before each Aurora present.
void HandleEvents(const AuroraEvent* events) noexcept;
void Draw() noexcept;
bool StartupScreenVisible() noexcept;
// Something of ours is open, so the game waits.
bool PausesGame() noexcept;
void NotifyStrapInputAccepted() noexcept;
void AdvancePresentedFrame() noexcept;
// Put host controllers back to a neutral state before the process ends.
void ReleaseControllers() noexcept;
} // namespace settings_overlay
