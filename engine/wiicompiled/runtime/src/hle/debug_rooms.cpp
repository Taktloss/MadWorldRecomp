#include "debug_rooms.h"

#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_log.h"

#include <cstdlib>
#include <array>
#include <atomic>
#include <bit>
#include <mutex>
#include <optional>
#include <utility>

namespace DebugRooms {
namespace {

constexpr uint32_t kGame = 0x80697E54u;
constexpr uint32_t kGameState = kGame + 0xBCu; // 0 loads a room, 1 runs it, 2 leaves it
constexpr uint32_t kGameRoom = kGame + 0xC0u;
constexpr uint32_t kChangeRoom = 0x80200A10u; // (game, room, argument), used by the world map as well
constexpr uint32_t kRoomTable = 0x805A3A98u;  // id, id, constructor, flags, name
// The room keeps its tasks in a list. The tutorial of room 104 (cTutorial) creates one lesson after another
// as its child, waits until it is closed and starts the real level after the last one (801380DC).
constexpr uint32_t kRoomObject = 0x80615E28u, kFirstTask = 0x4C;
constexpr uint32_t kTaskClass = 0x18, kTaskParent = 0x28, kTaskNext = 0x2C, kTaskClosed = 0x39;
constexpr uint32_t kTutorialClass = 0x805A524Cu;
constexpr uint32_t kFirstLesson = 0x805A52BCu, kLastLesson = 0x805A549Cu; // cItemPick to cBasicOperation
constexpr uint32_t kFirstTask104 = 0x805A527Cu; // cGetPoint: 200,000 points, with real enemies. This one stays.
constexpr uint32_t kCloseMethod = 0x10;
// The tutorial starts with scoring and its display switched off. The combo lesson switches them on again.
constexpr uint32_t kDisplayFlags = 0x80697E38u, kSceneFlags = 0x80697E4Cu, kNoScore = 0x26;
constexpr uint32_t kClearDisplayFlag = 0x8006F40Cu, kClearSceneFlag = 0x8005BAE0u; // (flags, number)
constexpr uint32_t kPlacePlayer = 0x80124988u; // (place, direction), used by the scripts, moves the Havok body as well
constexpr uint32_t kDemoFlags = 0x80603FE0u;   // highest bit: cutscene (IsDemoMode)
constexpr uint32_t kPauseMenu = 0x805C9D28u;   // 2 while the pause menu is open (80246ED0), otherwise 1
constexpr uint32_t kFirstLevelRoom = 0x100, kEndOfLevelRooms = 0xA00;
// The player object, and in it the motorbike from getting on (802CB580) to getting off (802CB6B4).
constexpr uint32_t kPlayer = 0x8069BCA8u, kPlayerBike = 0x28D8, kBikeClass = 0x805ACAC8u;
constexpr uint32_t kGameScore = kGame + 0x70u;
constexpr uint32_t kRequiredPoints = 0x80189C10u; // (room) -> points its boss asks for, shown before the level
// The gong in front of every boss (cBossSwitch) and the game's own function for its place.
constexpr uint32_t kBossSwitchClass = 0x805A48A0u, kSwitchOpen = 0x78, kSwitchPlace = 0x800DD44Cu; // (switch) -> 3 floats
constexpr float kGateDistance = 1.5f; // near enough for the gong's question
constexpr uint32_t kRoomEntry = 20, kMaxRooms = 64;

std::atomic<uint32_t> g_request{0};
std::mutex g_moveMutex;
std::optional<std::array<float, 3>> g_move;
bool g_endingTutorial = false; // main loop only
uint32_t g_bossRoom = 0;       // main loop only, room whose gate the player waits for

// Goes from 0 through 1 to 3 and back to 0 while the game starts up (notices, logos, title being built). Until then
// the main loop calls the room a second time per step (80200638), even right after a change has deleted it, and
// before the first step the level's module would land at another address: a jump would crash either way.
bool StartedUp() {
    constexpr uint32_t kStartStep = 0x806A1798u;
    static bool begun = false, done = false; // main loop only
    const uint32_t step = Memory::Read32(kStartStep);
    begun |= step != 0;
    done |= begun && step == 0;
    return done;
}

template <typename Match> uint32_t FindTask(Match match) {
    const uint32_t room = Memory::Read32(kRoomObject);
    uint32_t task = room != 0 ? Memory::Read32(room + kFirstTask) : 0;
    for (int left = 256; task != 0 && left > 0; --left, task = Memory::Read32(task + kTaskNext)) {
        if (Memory::Read8(task + kTaskClosed) == 0 && match(task, Memory::Read32(task + kTaskClass))) return task;
    }
    return 0;
}

uint32_t FindTutorial() {
    return FindTask([](uint32_t, uint32_t type) { return type == kTutorialClass; });
}

// Closes the running lesson the way the game does. The tutorial then goes on by itself.
void CloseLesson(CpuContext* cpu) {
    const uint32_t tutorial = Current() == kTutorialRoom ? FindTutorial() : 0;
    if (tutorial == 0 || FindTask([](uint32_t, uint32_t type) { return type == kFirstTask104; }) != 0) {
        g_endingTutorial = false;
        for (const auto& [function, flags] : {std::pair{kClearDisplayFlag, kDisplayFlags}, {kClearSceneFlag, kSceneFlags}}) {
            CpuContext call = *cpu;
            call.gpr[3] = flags;
            call.gpr[4] = kNoScore;
            InvokeIndirectCpu(function, &call);
        }
        RT_LOGF(RT_TAG_OS, "debug: no more lessons\n");
        return;
    }
    const uint32_t lesson = FindTask([tutorial](uint32_t task, uint32_t type) {
        return type >= kFirstLesson && type <= kLastLesson && Memory::Read32(task + kTaskParent) == tutorial;
    });
    if (lesson == 0) return;
    const uint32_t type = Memory::Read32(lesson + kTaskClass);
    // WIICOMPILED_TUTORIAL_LESSON=805A52FC: stop before this lesson instead, to test it alone.
    static const char* const wanted = std::getenv("WIICOMPILED_TUTORIAL_LESSON");
    if (wanted != nullptr && std::strtoul(wanted, nullptr, 16) == type) {
        g_endingTutorial = false;
        RT_LOGF(RT_TAG_OS, "debug: stopped at lesson %08X\n", type);
        return;
    }
    RT_LOGF(RT_TAG_OS, "debug: closing lesson %08X\n", type);
    CpuContext call = *cpu;
    call.gpr[3] = lesson;
    InvokeIndirectCpu(Memory::Read32(type + kCloseMethod), &call);
}

void GoToBoss(CpuContext* cpu) {
    if (Current() != g_bossRoom) {
        RT_LOGF(RT_TAG_OS, "debug: left room %X before its boss gate opened\n", g_bossRoom);
        g_bossRoom = 0;
        return;
    }
    if ((Memory::Read32(kDemoFlags) >> 31) != 0) return;
    CpuContext call = *cpu;
    call.gpr[3] = g_bossRoom;
    InvokeIndirectCpu(kRequiredPoints, &call);
    if (const uint32_t points = call.gpr[3]; Memory::Read32(kGameScore) < points) {
        RT_LOGF(RT_TAG_OS, "debug: score %u -> %u for the boss\n", Memory::Read32(kGameScore), points);
        Memory::Write32(kGameScore, points);
        return;
    }
    const uint32_t gate = FindTask([](uint32_t, uint32_t type) { return type == kBossSwitchClass; });
    if (gate == 0 || Memory::Read8(gate + kSwitchOpen) == 0) return;
    call = *cpu;
    call.gpr[3] = gate;
    InvokeIndirectCpu(kSwitchPlace, &call);
    const uint32_t place = call.gpr[3];
    const auto axis = [place](uint32_t i) { return std::bit_cast<float>(Memory::Read32(place + i * 4)); };
    RT_LOGF(RT_TAG_OS, "debug: boss gate open at %.1f %.1f %.1f\n", axis(0), axis(1), axis(2));
    Move(axis(0), axis(1) + 0.3f, axis(2) + kGateDistance);
    g_bossRoom = 0;
}

void MovePlayer(CpuContext* cpu) {
    if ((Memory::Read32(kDemoFlags) >> 31) != 0) return;
    std::array<float, 3> place;
    {
        const std::lock_guard lock(g_moveMutex);
        if (!g_move) return;
        place = *g_move;
        g_move.reset();
    }
    RT_LOGF(RT_TAG_OS, "debug: player to %.1f %.1f %.1f\n", place[0], place[1], place[2]);
    CpuContext call = *cpu;
    call.gpr[1] -= 0x40; // room for the place above the callee's frame
    const uint32_t vector = call.gpr[1] + 0x10;
    for (uint32_t i = 0; i < 3; ++i) Memory::Write32(vector + i * 4, std::bit_cast<uint32_t>(place[i]));
    call.gpr[3] = vector;
    call.fpr[1].d = 0.0;
    InvokeIndirectCpu(kPlacePlayer, &call);
}

std::string Text(uint32_t address) {
    std::string text;
    while (text.size() < 40) {
        const char c = static_cast<char>(Memory::Read8(address + static_cast<uint32_t>(text.size())));
        if (c < 0x20 || c > 0x7E) break;
        text.push_back(c);
    }
    return text;
}

} // namespace

std::vector<Room> List() {
    std::vector<Room> rooms;
    for (uint32_t i = 0; i < kMaxRooms; ++i) {
        const uint32_t entry = kRoomTable + i * kRoomEntry;
        const uint32_t id = Memory::Read32(entry), name = Memory::Read32(entry + 16);
        if (id == 0 || id >= 0xFFF || name < 0x80500000u || name >= 0x80600000u) break;
        rooms.push_back({id, Text(name)});
    }
    return rooms;
}

bool InFight() {
    const uint32_t room = Current();
    return room >= kFirstLevelRoom && room < kEndOfLevelRooms && Memory::Read32(kGameState) == 1 &&
           (Memory::Read32(kDemoFlags) >> 31) == 0 && Memory::Read32(kPauseMenu) != 2;
}

bool InCutscene() { return Current() != 0 && Memory::Read32(kGameState) == 1 && (Memory::Read32(kDemoFlags) >> 31) != 0; }

bool OnBike() {
    if (!InFight()) return false;
    const auto object = [](uint32_t address) { return address >= 0x80000000u && address < 0x817F0000u && address % 4 == 0; };
    const uint32_t player = Memory::Read32(kPlayer);
    const uint32_t bike = object(player) ? Memory::Read32(player + kPlayerBike) : 0;
    return object(bike) && Memory::Read32(bike) == kBikeClass;
}

uint32_t Current() { return Memory::Read32(kGameRoom); }

void Request(uint32_t id) { g_request.store(id); }

void Move(float x, float y, float z) {
    const std::lock_guard lock(g_moveMutex);
    g_move = {x, y, z};
}

void Service(CpuContext* cpu) {
    const bool startedUp = StartedUp();
    if (Memory::Read32(kGameState) != 1) return;
    if (g_bossRoom != 0) GoToBoss(cpu);
    MovePlayer(cpu);
    if (g_request.load() == 0 && !g_endingTutorial) return;
    if (g_endingTutorial) CloseLesson(cpu);
    if (g_request.load() == 0 || !startedUp) return;
    const uint32_t id = g_request.exchange(0);
    if (id == kEndTutorial) {
        g_endingTutorial = Current() == kTutorialRoom && FindTutorial() != 0;
        RT_LOGF(RT_TAG_OS, "debug: end tutorial%s\n", g_endingTutorial ? "" : " ignored, there is none");
        return;
    }
    if (id == kGoToBoss) {
        g_bossRoom = Current();
        RT_LOGF(RT_TAG_OS, "debug: to the boss of room %X\n", g_bossRoom);
        return;
    }
    bool known = false;
    for (const Room& room : List()) known |= room.id == id;
    RT_LOGF(RT_TAG_OS, "debug: room %X -> %X%s\n", Current(), id, known ? "" : " ignored, no such room");
    if (!known) return;
    CpuContext call = *cpu;
    call.gpr[3] = kGame;
    call.gpr[4] = id;
    call.gpr[5] = 0;
    InvokeIndirectCpu(kChangeRoom, &call);
}

} // namespace DebugRooms
