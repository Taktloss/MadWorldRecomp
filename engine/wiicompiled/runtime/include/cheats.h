#pragma once

// Cheats of the setup menu. All of them are off when the program starts and none is remembered.

#include <atomic>
#include <cstdint>

namespace Cheats {

inline std::atomic<bool> g_fullHealth{false};
inline std::atomic<bool> g_keepLives{false};
inline std::atomic<bool> g_fullSaw{false};
inline std::atomic<bool> g_weakEnemies{false};

constexpr uint32_t kGiftPoints = 100000;
// Adds kGiftPoints to the score of the running level.
void GivePoints();
// Called by the main loop between two steps.
void Service();

} // namespace Cheats
