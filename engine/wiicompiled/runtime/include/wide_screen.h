#pragma once

// More picture instead of bars or distortion on screens that are not 16:9. The game goes on drawing into its 640x448
// lines, which are stretched over the whole window; everything it draws is narrowed by the same factor beforehand.

#include <algorithm>
#include <cstdint>

struct CpuContext;

namespace WideScreen {

struct Factors {
    float x = 1, y = 1; // how much more than the game's own picture the window shows; one of them is always 1
    bool operator==(const Factors&) const = default;
};

inline Factors For(uint32_t width, uint32_t height, float ownAspect) {
    if (width == 0 || height == 0) return {};
    const float ratio = std::clamp(static_cast<float>(width) / static_cast<float>(height) / ownAspect, 0.5f, 2.25f); // up to 32:9
    if (ratio > 0.995f && ratio < 1.005f) return {};
    return ratio > 1 ? Factors{ratio, 1} : Factors{1, 1 / ratio};
}

// The game's flat drawings (displays, menus, videos) use 640x360 units, or 853x480 before the first menu. The
// full-screen effects use 640x448 and have to keep covering everything.
inline bool IsFlatDrawing(const float* m, bool orthographic) {
    const auto same = [](float a, float b) { return a > b - 1e-5f && a < b + 1e-5f; };
    return orthographic && same(m[3], -1) && same(m[7], 1) &&
           ((same(m[0], 2 / 640.0f) && same(m[5], -2 / 360.0f)) || (same(m[0], 2 / 853.0f) && same(m[5], -2 / 480.0f)));
}

// Where one axis of a flat drawing goes, still in the game's units: position * scale + shift.
struct Axis {
    float scale = 1, shift = 0;
};

inline Axis Middle(float factor, float size) { return {1 / factor, size / 2 * (1 - 1 / factor)}; }

// One part of a menu or display, from low to high on this axis. Usually it stays in the middle. But what fills the
// picture (fades, dot patterns, noise, also while it slides in) goes on filling it, what waits outside stays outside,
// and a cover at the edge (fillsOther: as long as the edge) reaches to the new edge.
inline Axis ForPart(float low, float high, float size, float factor, bool fillsOther, bool inWorld) {
    constexpr float slack = 0.5f;
    const Axis middle = Middle(factor, size);
    if (factor == 1 || high - low >= size - slack) return {};
    const bool closeCover = fillsOther && low < size + 60 && high > -60; // may be just outside for a moment
    if (!inWorld && !closeCover && (low >= size - slack || high <= slack)) return {};
    if (!fillsOther || high - low < 1) return middle;
    const float to = low <= slack && high < size - slack ? low : low * middle.scale + middle.shift;
    const float end = high >= size - slack && low > slack ? high : high * middle.scale + middle.shift;
    const float scale = (end - to) / (high - low);
    return {scale, to - low * scale};
}

// The displays during play belong to a side of the picture. The number is the one in the game's own list of flat drawings
// (section IDT of etc/core_*.idd), -1 is left or top, 1 right or bottom, 0 stays in the middle.
struct Side {
    int x = 0, y = 0;
};

inline Side SideOf(uint32_t display, float x, float y) {
    switch (display) {
    case 0x24: // map
    case 0x36: // Deathwatch challenge
    case 0x37: // speedometer
        return {-1, 1};
    case 0x1F: // a boss's energy
        return {-1, -1};
    case 0x04: // dots on the map; the game uses the same drawing elsewhere, too
    case 0x12:
        return x < 150 && y > 220 ? Side{-1, 1} : Side{};
    case 0x1D: // points
    case 0x25: // Jack's energy, weapon and what belongs to it
    case 0x26:
    case 0x27:
    case 0x39: // lives
        return {1, 1};
    case 0x18: // what a kill brings
        return {1, 0};
    case 0x33: // two players: target, points and energy, once in each half
        return {1, 0};
    case 0x06: // digits; on the board of a bonus round they follow it
    case 0x47:
        return x > 490 && y < 130 ? Side{1, -1} : Side{};
    case 0x1C: // time and points of a bonus round
    case 0x28:
    case 0x4A: // Agent XIII's messages
        return {1, -1};
    default:
        return {};
    }
}

// amount: 0 leaves it where it is on a 16:9 screen, 1 puts it as close to the edge of the window as it was to the old one.
inline Axis ToSide(float size, float factor, int side, float amount) {
    Axis axis = Middle(factor, size);
    axis.shift += static_cast<float>(side) * amount * axis.shift;
    return axis;
}

inline void Apply(float* m, Axis x, Axis y) {
    m[3] += m[0] * x.shift;
    m[0] *= x.scale;
    m[7] += m[5] * y.shift;
    m[5] *= y.scale;
}

Factors Current();
void Set(Factors factors); // on the thread that runs the game
void SetDisplaysToEdge(int percent); // any thread
void AdaptFlatDrawing(CpuContext* cpu, float* matrix); // when the game sets the projection for one
void EndPicture(); // the game has finished one
bool InBossFight(); // a boss's energy was shown in this room within the last five minutes; only known while the picture is wider

} // namespace WideScreen
