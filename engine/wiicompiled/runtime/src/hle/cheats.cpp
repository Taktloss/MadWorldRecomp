#include "cheats.h"

#include "debug_rooms.h"
#include "memory.h"
#include "runtime_log.h"

#include <bit>
#include <cstdlib>
#include <string_view>

namespace Cheats {
namespace {

constexpr uint32_t kPlayer = 0x8069BCA8u;
constexpr uint32_t kLife = 0xEC, kFullLife = 0xEE; // of every figure, 16 bits
constexpr uint32_t kSawFuel = 0x112C;              // of the player, 802CBE0C uses it up, a medicine fills it to 240
constexpr float kFullTank = 240.0f;
constexpr uint32_t kLives = 0x80616844u, kStartLives = 2;
constexpr uint32_t kScore = 0x80697EC4u, kMostPoints = 99999999u;
// The game's list of enemies (cEmObjList, walked like in 801E1114): node with figure and next node.
constexpr uint32_t kEnemies = 0x80694A44u, kFirstNode = 0x14, kEndNode = 0x18, kNextNode = 8;
constexpr uint32_t kMostNormalLife = 1000; // bosses have more and keep it, their fights follow their life

constexpr uint32_t kBossBar = 0x8069D45Cu + 0xE50, kBarValue = 0x24; // the bar at the top, a float

std::atomic<uint32_t> g_gift{0};

bool IsObject(uint32_t address) {
    return address % 4 == 0 && ((address >= 0x80000000u && address < 0x817F0000u) || (address >= 0x90000000u && address < 0x93FF0000u));
}

bool BossFight() {
    const uint32_t bar = Memory::Read32(kBossBar);
    return IsObject(bar) && std::bit_cast<float>(Memory::Read32(bar + kBarValue)) > 0.0f;
}

void WeakenEnemies(uint32_t player) {
    if (BossFight()) return;
    const uint32_t end = Memory::Read32(kEnemies + kEndNode);
    uint32_t node = Memory::Read32(kEnemies + kFirstNode);
    for (int left = 256; left > 0 && node != end && IsObject(node); --left, node = Memory::Read32(node + kNextNode)) {
        const uint32_t enemy = Memory::Read32(node);
        if (!IsObject(enemy) || enemy == player) continue;
        const uint32_t life = Memory::Read16(enemy + kLife), full = Memory::Read16(enemy + kFullLife);
        if (life > 1 && life <= full && full <= kMostNormalLife) Memory::Write16(enemy + kLife, 1);
    }
}

// WIICOMPILED_CHEATS="life lives saw weak" for test runs without the menu.
void ReadEnvironment() {
    const char* const text = std::getenv("WIICOMPILED_CHEATS");
    if (text == nullptr) return;
    const std::string_view words = text;
    g_fullHealth = words.find("life") != std::string_view::npos;
    g_keepLives = words.find("lives") != std::string_view::npos;
    g_fullSaw = words.find("saw") != std::string_view::npos;
    g_weakEnemies = words.find("weak") != std::string_view::npos;
    RT_LOGF(RT_TAG_OS, "cheats: %s\n", text);
}

} // namespace

void GivePoints() { g_gift.fetch_add(kGiftPoints); }

void Service() {
    static const bool read = (ReadEnvironment(), true);
    (void)read;
    if (!DebugRooms::InFight()) return;
    const uint32_t player = Memory::Read32(kPlayer);
    if (!IsObject(player)) return;
    // Never bring a figure back that is already dead: its fall is running.
    const uint32_t life = Memory::Read16(player + kLife), full = Memory::Read16(player + kFullLife);
    if (g_fullHealth && life != 0 && life < full) Memory::Write16(player + kLife, static_cast<uint16_t>(full));
    if (g_fullSaw) Memory::Write32(player + kSawFuel, std::bit_cast<uint32_t>(kFullTank));
    if (g_keepLives && Memory::Read32(kLives) < kStartLives) Memory::Write32(kLives, kStartLives);
    if (g_weakEnemies) WeakenEnemies(player);
    if (const uint32_t gift = g_gift.exchange(0); gift != 0) {
        const uint32_t score = Memory::Read32(kScore);
        Memory::Write32(kScore, score < kMostPoints - gift ? score + gift : kMostPoints);
    }
}

} // namespace Cheats
