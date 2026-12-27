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
    const auto near = [](float a, float b) { return a > b - 1e-5f && a < b + 1e-5f; };
    return orthographic && near(m[3], -1) && near(m[7], 1) &&
           ((near(m[0], 2 / 640.0f) && near(m[5], -2 / 360.0f)) || (near(m[0], 2 / 853.0f) && near(m[5], -2 / 480.0f)));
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
    if (!inWorld && (low >= size - slack || high <= slack)) return {};
    if (!fillsOther || high - low < 1) return middle;
    const float to = low <= slack ? low : low * middle.scale + middle.shift;
    const float end = high >= size - slack ? high : high * middle.scale + middle.shift;
    const float scale = (end - to) / (high - low);
    return {scale, to - low * scale};
}

inline void Apply(float* m, Axis x, Axis y) {
    m[3] += m[0] * x.shift;
    m[0] *= x.scale;
    m[7] += m[5] * y.shift;
    m[5] *= y.scale;
}

Factors Current();
void Set(Factors factors); // on the thread that runs the game
void AdaptFlatDrawing(CpuContext* cpu, float* matrix); // when the game sets the projection for one
void EndPicture(); // the game has finished one

} // namespace WideScreen
