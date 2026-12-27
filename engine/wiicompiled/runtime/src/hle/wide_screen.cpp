#include "wide_screen.h"

#include "debug_rooms.h"
#include "hle_stubs.h"
#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_log.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string_view>

namespace {
WideScreen::Factors g_factors;
WideScreen::Axis g_partX, g_partY; // where the part goes that is being drawn

constexpr uint32_t kCameras = 0x8069BD40u, kCameraSize = 0x324u, kCameraCount = 5;
constexpr uint32_t kProjection = 0x244u; // 4x4 matrix, then the values it was made from
constexpr uint32_t kFovy = 0x288u, kAspect = 0x28Cu, kNear = 0x2B4u, kFar = 0x2B8u;

float Read(uint32_t address) { return Memory::ReadFloat32(address); }

// The last points of the world that landed beside the game's own picture. What the game draws there belongs to them
// (marks over enemies, for example) and is not something that waits outside.
struct BesidePoint {
    float x, y;
    uint32_t picture;
};
std::array<BesidePoint, 32> g_besidePoints;
uint32_t g_besideCount = 0, g_picture = 0;
uint32_t g_bossRoom = 0, g_bossPicture = 0; // where and when a boss's energy was last shown

std::atomic<float> g_toEdge = 1.0f;

// The game keeps the list of its flat drawings (etc/core_*.idd) in memory from the start on, but no pointer to it. Its
// head is the same in all four languages: name, 72 entries, then pairs of number and place, beginning with 0 and 0x248.
struct DisplayList {
    static constexpr uint32_t kCount = 72;
    uint32_t address = 0, nextSearch = 0;
    std::array<std::array<uint32_t, 2>, kCount> entries; // place, number

    bool IsAt(uint32_t a) const {
        return Memory::Read32(a) == 0x49445400u && Memory::Read32(a + 4) == kCount && Memory::Read32(a + 8) == 0 &&
               Memory::Read32(a + 12) == 0x248u;
    }

    bool Find() {
        if (address != 0 && IsAt(address)) return true;
        if (address == 0 && g_picture < nextSearch) return false;
        address = 0;
        nextSearch = g_picture + 60;
        constexpr uint32_t start = 0x90000000u, size = 0x04000000u;
        constexpr char head[] = "IDT\0\0\0\0\x48\0\0\0\0\0\0\x02\x48";
        const char* memory = reinterpret_cast<const char*>(Memory::GetPointer(start, size));
        if (memory == nullptr) return false;
        const size_t at = std::string_view(memory, size).find(std::string_view(head, 16));
        if (at == std::string_view::npos) return false;
        address = start + static_cast<uint32_t>(at);
        for (uint32_t i = 0; i < kCount; ++i) {
            entries[i] = {Memory::Read32(address + 12 + i * 8), Memory::Read32(address + 8 + i * 8)};
        }
        std::sort(entries.begin(), entries.end());
        return true;
    }

    // The number of the drawing whose data is at this address, or -1.
    int64_t Number(uint32_t data) {
        if (data < 0x90000000u || !Find() || data < address + entries.front()[0]) return -1;
        const uint32_t place = data - address;
        if (place >= entries.back()[0] + 0x2000u) return -1;
        const auto next = std::upper_bound(entries.begin(), entries.end(), std::array<uint32_t, 2>{place, 0xFFFFFFFFu});
        return (*std::prev(next))[1];
    }
};
DisplayList g_displays;

// Agent XIII's message is on a board; its letters are not in the list and follow the board they are on.
struct {
    float low[2], high[2];
    uint32_t picture = 0;
} g_board;

// WIICOMPILED_DISPLAY_TRACE=1: one line whenever a flat drawing appears after at least a second without it.
void TraceDisplay(int64_t number, const float* low, const float* high) {
    static const char* const trace = std::getenv("WIICOMPILED_DISPLAY_TRACE");
    if (trace == nullptr || *trace != '1' || number < 0) return;
    static std::map<std::array<int, 3>, uint32_t> seen; // number and rough place -> last picture
    const auto [entry, isNew] = seen.try_emplace({static_cast<int>(number), static_cast<int>(low[0] / 40), static_cast<int>(low[1] / 40)}, 0);
    if (isNew || g_picture - entry->second > 30) {
        RT_LOGF(RT_TAG_GX, "display %02X room %03X x %.0f..%.0f y %.0f..%.0f picture %u\n", static_cast<unsigned>(number), DebugRooms::Current(),
                low[0], high[0], low[1], high[1], g_picture);
    }
    entry->second = g_picture;
}

WideScreen::Side SideOfPart(uint32_t part, const float* low, const float* high) {
    const uint32_t owner = Memory::Read32(part + 0x50u);
    if (!Memory::Contains(owner, 0x1Cu)) return {};
    const int64_t number = g_displays.Number(Memory::Read32(owner + 0x18u));
    TraceDisplay(number, low, high);
    if (number == 0x1F) {
        g_bossRoom = DebugRooms::Current();
        g_bossPicture = g_picture;
    }
    if (number < 0) {
        const bool onBoard = g_picture - g_board.picture <= 1 && low[0] >= g_board.low[0] - 1 && low[1] >= g_board.low[1] - 1 &&
                             high[0] <= g_board.high[0] + 1 && high[1] <= g_board.high[1] + 1;
        return onBoard ? WideScreen::SideOf(0x4A, 0, 0) : WideScreen::Side{};
    }
    if (number == 0x4A && high[0] - low[0] > 200) {
        std::copy_n(low, 2, g_board.low);
        std::copy_n(high, 2, g_board.high);
        g_board.picture = g_picture;
    }
    return WideScreen::SideOf(static_cast<uint32_t>(number), (low[0] + high[0]) / 2, (low[1] + high[1]) / 2);
}

bool IsAtWorldPoint(const float* low, const float* high) {
    constexpr float reach = 60;
    for (uint32_t i = 0; i < std::min<uint32_t>(g_besideCount, g_besidePoints.size()); ++i) {
        const auto& p = g_besidePoints[i];
        if (g_picture - p.picture <= 2 && p.x > low[0] - reach && p.x < high[0] + reach && p.y > low[1] - reach &&
            p.y < high[1] + reach) return true;
    }
    return false;
}
} // namespace

namespace WideScreen {
Factors Current() { return g_factors; }

void EndPicture() { ++g_picture; }

bool InBossFight() {
    return g_bossRoom != 0 && g_bossRoom == DebugRooms::Current() && g_picture - g_bossPicture < 5 * 60 * 30; // it can hide for more than a minute
}

void SetDisplaysToEdge(int percent) { g_toEdge.store(static_cast<float>(percent) / 100, std::memory_order_relaxed); }

// MadWorld 0x800D0A38 draws one part of a menu or display and sets the projection first. r25 is the part: its corner
// points (x, y, z) are at +0x34, or from number +0x1C on in a shared list if that is not negative; +0x48 says how many.
void AdaptFlatDrawing(CpuContext* cpu, float* matrix) {
    if (g_factors == Factors{} || !IsFlatDrawing(matrix, true)) return;
    const float width = 2 / matrix[0], height = -2 / matrix[5];
    Axis x = Middle(g_factors.x, width), y = Middle(g_factors.y, height);
    if (cpu->lr == 0x800D0B14u) {
        const uint32_t part = cpu->gpr[25], count = Memory::Read32(part + 0x48u);
        const int32_t first = static_cast<int32_t>(Memory::Read32(part + 0x1Cu));
        const uint32_t points = first < 0 ? Memory::Read32(part + 0x34u) : Memory::Read32(0x8069E26Cu) + first * 12u;
        if (count != 0 && count <= 0xFFFFu && Memory::Contains(points, count * 12u)) {
            float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
            for (uint32_t i = 0; i < count; ++i) {
                for (uint32_t axis = 0; axis < 2; ++axis) {
                    const float value = Read(points + i * 12u + axis * 4u);
                    low[axis] = std::min(low[axis], value);
                    high[axis] = std::max(high[axis], value);
                }
            }
            const Side side = SideOfPart(part, low, high);
            const float toEdge = g_toEdge.load(std::memory_order_relaxed);
            const bool inWorld = IsAtWorldPoint(low, high);
            const bool fillsX = high[0] - low[0] >= 0.75f * width, fillsY = high[1] - low[1] >= 0.75f * height;
            x = side.x != 0 ? ToSide(width, g_factors.x, side.x, toEdge) : ForPart(low[0], high[0], width, g_factors.x, fillsY, inWorld);
            y = side.y != 0 ? ToSide(height, g_factors.y, side.y, toEdge) : ForPart(low[1], high[1], height, g_factors.y, fillsX, inWorld);
        }
    }
    Apply(matrix, x, y);
    g_partX = x;
    g_partY = y;
}

void Set(Factors factors) {
    if (factors == g_factors) return;
    const Factors before = g_factors;
    g_factors = factors;
    RT_LOGF(RT_TAG_GX, "picture %.3f times wider and %.3f times higher than the game's own\n", factors.x, factors.y);
    if (::GuestRegion::Current() != ::GuestRegion::Id::Rzzp8p) return;
    for (uint32_t i = 0; i < kCameraCount; ++i) { // the game sets them only now and then
        const uint32_t matrix = kCameras + i * kCameraSize + kProjection;
        Memory::WriteFloat32(matrix, Read(matrix) * before.x / factors.x);
        Memory::WriteFloat32(matrix + 0x14u, Read(matrix + 0x14u) * before.y / factors.y);
    }
}
} // namespace WideScreen

// MadWorld 0x8007F90C cCamera::setProjection(fovy, aspect, near, far). Only the matrix gets wider. Drawing, leaving out
// what is off the screen (cObj::ckBoundingBox, ckBoundingSphere) and get2DPos all use it. The kept aspect stays the
// game's own, because the game passes it in again.
extern "C" void SetCameraProjection_MadWorld(CpuContext* cpu)
{
    const uint32_t camera = cpu->gpr[3];
    const float fovy = static_cast<float>(cpu->fpr[1].d), aspect = static_cast<float>(cpu->fpr[2].d);
    const float nearPlane = static_cast<float>(cpu->fpr[3].d), farPlane = static_cast<float>(cpu->fpr[4].d);
    cpu->gpr[3] = camera + kProjection;
    InvokeIndirectCpu(0x803066BCu, cpu); // C_MTXPerspective
    const uint32_t matrix = camera + kProjection;
    Memory::WriteFloat32(matrix, Read(matrix) / g_factors.x);
    Memory::WriteFloat32(matrix + 0x14u, Read(matrix + 0x14u) / g_factors.y);
    Memory::WriteFloat32(camera + kFovy, fovy);
    Memory::WriteFloat32(camera + kAspect, aspect);
    Memory::WriteFloat32(camera + kNear, nearPlane);
    Memory::WriteFloat32(camera + kFar, farPlane);
}
PPC_NATIVE_OVERRIDE_VOID(F007F90C, SetCameraProjection_MadWorld, (CpuContext* ctx), (ctx));

// MadWorld 0x8021FE44 cViewPort::get2DPos(out, point): where a point of the world is on the screen, in the units of the
// flat drawings. Those are narrowed towards the middle, so the result moves outwards by the same factor.
extern "C" void ScreenPosition_MadWorld(CpuContext* cpu)
{
    const uint32_t viewport = cpu->gpr[3], out = cpu->gpr[4], point = cpu->gpr[5];
    const uint32_t camera = Memory::Read32(viewport);
    const float in[3] = {Read(point), Read(point + 4), Read(point + 8)};
    cpu->gpr[3] = camera;
    InvokeIndirectCpu(0x8007F85Cu, cpu); // the camera's view matrix
    const uint32_t view = cpu->gpr[3];
    float eye[4] = {0, 0, 0, 1};
    for (uint32_t r = 0; r < 3; ++r) {
        const uint32_t row = view + r * 16;
        eye[r] = Read(row) * in[0] + Read(row + 4) * in[1] + Read(row + 8) * in[2] + Read(row + 12);
    }
    float clip[4] = {};
    for (uint32_t r = 0; r < 4; ++r) {
        for (uint32_t c = 0; c < 4; ++c) clip[r] += Read(camera + kProjection + r * 16 + c * 4) * eye[c];
    }
    const float x = Read(viewport + 4) + 0.5f * Read(viewport + 0xC) * (1 + clip[0] / clip[3]);
    const float y = 180 - 180 * (clip[1] / clip[3]) + Read(viewport + 8) - 16;
    const float wideX = 320 + (x - 320) * g_factors.x, wideY = 180 + (y - 180) * g_factors.y;
    if (clip[3] > 0 && x >= 0 && x <= 640 && y >= 0 && y <= 360 && (wideX < 0 || wideX > 640 || wideY < 0 || wideY > 360)) {
        g_besidePoints[g_besideCount++ % g_besidePoints.size()] = {wideX, wideY, g_picture};
    }
    Memory::WriteFloat32(out, wideX);
    Memory::WriteFloat32(out + 4, wideY);
    Memory::WriteFloat32(out + 8, clip[2] / clip[3]);
}
PPC_NATIVE_OVERRIDE_VOID(F021FE44, ScreenPosition_MadWorld, (CpuContext* ctx), (ctx));

// MadWorld 0x80306500 C_MTXLightOrtho(matrix, top, bottom, left, right, scaleS, scaleT, transS, transT). The function
// above (0x800D0A38) cuts some parts, the portraits before a boss, with a picture of the screen. It looks that up by
// their place on the screen, so the lookup has to follow where the part really goes.
extern "C" void ScreenMask_MadWorld(CpuContext* cpu)
{
    const auto arg = [&](int i) { return static_cast<float>(cpu->fpr[i].d); };
    const float top = arg(1), bottom = arg(2), left = arg(3), right = arg(4);
    float matrix[12] = {2 / (right - left) * arg(5), 0, 0, -(right + left) / (right - left) * arg(5) + arg(7),
                        0, 2 / (top - bottom) * arg(6), 0, -(top + bottom) / (top - bottom) * arg(6) + arg(8),
                        0, 0, 0, 1};
    if (g_factors != WideScreen::Factors{} && cpu->lr == 0x800D146Cu) WideScreen::Apply(matrix, g_partX, g_partY);
    for (uint32_t i = 0; i < 12; ++i) Memory::WriteFloat32(cpu->gpr[3] + i * 4u, matrix[i]);
}
PPC_NATIVE_OVERRIDE_VOID(F0306500, ScreenMask_MadWorld, (CpuContext* ctx), (ctx));
