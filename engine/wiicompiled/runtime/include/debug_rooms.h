#pragma once

// Jumps to any room of MadWorld through the game's own room change, for testing.

#include <cstdint>
#include <string>
#include <vector>

struct CpuContext;

namespace DebugRooms {

struct Room {
    uint32_t id;
    std::string name; // from the game's own table
};

constexpr uint32_t kTutorialRoom = 0x104;
// Request() with this instead of a room ends the tutorial of the first level the way the game does.
constexpr uint32_t kEndTutorial = 1;
// Request() with this gives the player the points the boss of the current level asks for, waits until the
// level opens the boss gate and puts the player in front of it. Without such a gate it waits until the level is left.
constexpr uint32_t kGoToBoss = 2;

std::vector<Room> List();
uint32_t Current(); // 0 before the game has started
// The player controls Jack: a level is running, without a cutscene and without the game's pause menu.
bool InFight();
// A scene in game graphics runs by itself.
bool InCutscene();
// The player sits on the motorbike, where the two hands mean two sides.
bool OnBike();
void Request(uint32_t id);
// Puts the player at a place in the current room, once no cutscene is running.
void Move(float x, float y, float z);
// Called by the main loop between two steps, where the game itself may change rooms.
void Service(CpuContext* cpu);

} // namespace DebugRooms
