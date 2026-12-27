#pragma once

// Draws the button symbols that replace the Wii's in the game's prompts: black, white and transparent, at any size.
// Everything is made of simple shapes, strokes included, so no picture or font file is needed and tests can run it alone.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Prompts {

struct Picture {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
};

namespace Draw {

struct Point { float x, y; };

class Canvas {
public:
    Canvas(int width, int height) : m_picture{width, height, std::vector<uint8_t>(static_cast<size_t>(width) * height * 4)} {}

    // `distance` is negative inside the shape, in pixels.
    template <typename Distance>
    void Fill(bool white, const Distance& distance) {
        for (int y = 0; y < m_picture.height; ++y) {
            for (int x = 0; x < m_picture.width; ++x) {
                const float cover = std::clamp(0.5f - distance(Point{x + 0.5f, y + 0.5f}), 0.0f, 1.0f);
                if (cover <= 0) continue;
                uint8_t* p = &m_picture.rgba[(static_cast<size_t>(y) * m_picture.width + x) * 4];
                const float below = p[3] / 255.0f * (1 - cover), alpha = cover + below;
                const float shade = ((white ? 1.0f : 0.0f) * cover + p[0] / 255.0f * below) / alpha;
                p[0] = p[1] = p[2] = static_cast<uint8_t>(std::lround(shade * 255));
                p[3] = static_cast<uint8_t>(std::lround(alpha * 255));
            }
        }
    }
    void Disc(Point c, float radius, bool white) {
        Fill(white, [=](Point p) { return std::hypot(p.x - c.x, p.y - c.y) - radius; });
    }
    void Box(Point c, float halfWidth, float halfHeight, float corner, bool white) {
        corner = std::min({corner, halfWidth, halfHeight});
        Fill(white, [=](Point p) {
            const float dx = std::fabs(p.x - c.x) - halfWidth + corner, dy = std::fabs(p.y - c.y) - halfHeight + corner;
            return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - corner;
        });
    }
    void Line(Point a, Point b, float thickness, bool white) {
        Fill(white, [=](Point p) {
            const float x = b.x - a.x, y = b.y - a.y, length = x * x + y * y;
            const float t = length > 0 ? std::clamp(((p.x - a.x) * x + (p.y - a.y) * y) / length, 0.0f, 1.0f) : 0.0f;
            return std::hypot(p.x - a.x - t * x, p.y - a.y - t * y) - thickness / 2;
        });
    }
    // A solid arrow head pointing along (dx, dy), one of the four main directions.
    void Head(Point tip, float dx, float dy, float size, bool white) {
        Fill(white, [=](Point p) {
            const float along = (tip.x - p.x) * dx + (tip.y - p.y) * dy, aside = std::fabs((p.x - tip.x) * dy + (p.y - tip.y) * dx);
            return std::max(along - size, (aside - along) * 0.7071f);
        });
    }
    void Place(const Picture& from, int left, int top) {
        for (int y = 0; y < from.height; ++y) {
            for (int x = 0; x < from.width; ++x) {
                const uint8_t* s = &from.rgba[(static_cast<size_t>(y) * from.width + x) * 4];
                uint8_t* d = &m_picture.rgba[(static_cast<size_t>(y + top) * m_picture.width + x + left) * 4];
                for (int i = 0; i < 3; ++i) d[i] = static_cast<uint8_t>((s[i] * s[3] + d[i] * (255 - s[3]) + 127) / 255);
            }
        }
    }
    Picture Take() { return std::move(m_picture); }

private:
    Picture m_picture;
};

// Letters as strokes on a grid 4 wide and 6 high: pairs of digits are points, a blank lifts the pen.
inline const char* Strokes(char c) {
    switch (c) {
    case 'A': return "0602204246 0444"; case 'B': return "00063645443303 3342413000"; case 'C': return "4130100105163645";
    case 'D': return "00062644422000"; case 'E': return "40000646 0333"; case 'F': return "400006 0333"; case 'G': return "41301001051636454323";
    case 'H': return "0006 4046 0343"; case 'I': return "2026"; case 'J': return "404536160504"; case 'K': return "0006 4003 1346";
    case 'L': return "000646"; case 'M': return "0600234046"; case 'N': return "06004640"; case 'O': return "103041453616050110";
    case 'P': return "06003041423303"; case 'Q': return "103041453616050110 2446"; case 'R': return "06003041423303 2346";
    case 'S': return "4130100102134445361605"; case 'T': return "0040 2026"; case 'U': return "000516364540"; case 'V': return "002640";
    case 'W': return "0016233640"; case 'X': return "0046 4006"; case 'Y': return "002340 2326"; case 'Z': return "00400646";
    case '0': return "103041453616050110"; case '1': return "112026"; case '2': return "0110304142061646"; case '3': return "0110304142331333444536160505";
    case '4': return "36300444"; case '5': return "4000023342454536160505"; case '6': return "41301001051636454433130204"; case '7': return "004016";
    case '8': return "1030414233130405163645443313020110"; case '9': return "0516364541301001021343"; case '-': return "0343"; case '+': return "0343 2125";
    case '.': return "2626"; case ',': return "2516"; case '/': return "4006"; case '\\': return "0046"; case '=': return "0242 0444";
    case ';': return "2222 2516"; case '\'': return "2022"; case '[': return "30101636"; case ']': return "10303616"; case '#': return "1016 3036 0242 0444";
    default: return "";
    }
}

inline void Text(Canvas& canvas, std::string_view text, Point centre, float width, float height, bool white) {
    if (text.empty()) return;
    const float units = text.size() * 4.0f + (text.size() - 1) * 1.9f;
    const float thickness = text.size() > 2 ? 1.05f : 1.25f;
    const float scale = std::min(width / (units + thickness), height / (6 + thickness));
    float left = centre.x - units * scale / 2;
    const float top = centre.y - 3 * scale;
    for (const char c : text) {
        const char* s = Strokes(c);
        while (*s != 0) {
            if (*s == ' ') { ++s; continue; }
            Point last{left + (s[0] - '0') * scale, top + (s[1] - '0') * scale};
            s += 2;
            if (*s == 0 || *s == ' ') canvas.Line(last, last, thickness * scale, white);
            for (; *s != 0 && *s != ' '; s += 2) {
                const Point next{left + (s[0] - '0') * scale, top + (s[1] - '0') * scale};
                canvas.Line(last, next, thickness * scale, white);
                last = next;
            }
        }
        left += 5.9f * scale;
    }
}

inline void Arrow(Canvas& canvas, Point centre, char direction, float size, bool white) {
    const float dx = direction == 'l' ? -1.0f : direction == 'r' ? 1.0f : 0.0f, dy = direction == 'u' ? -1.0f : direction == 'd' ? 1.0f : 0.0f;
    canvas.Line({centre.x - dx * size * 0.45f, centre.y - dy * size * 0.45f}, centre, size * 0.24f, white);
    canvas.Head({centre.x + dx * size * 0.5f, centre.y + dy * size * 0.5f}, dx, dy, size * 0.5f, white);
}

// What stands on a key: a sign of its own ("<up>") or up to four letters.
inline void KeyFace(Canvas& canvas, std::string_view label, Point c, float width, float height, bool white) {
    const float s = std::min(width, height);
    if (label == "<up>" || label == "<down>" || label == "<left>" || label == "<right>") {
        Arrow(canvas, c, label[1], s, white);
    } else if (label == "<space>") {
        const float x = width * 0.42f, y = c.y + s * 0.22f, t = s * 0.15f;
        canvas.Line({c.x - x, y}, {c.x + x, y}, t, white);
        canvas.Line({c.x - x, y - s * 0.3f}, {c.x - x, y}, t, white);
        canvas.Line({c.x + x, y - s * 0.3f}, {c.x + x, y}, t, white);
    } else if (label == "<enter>") {
        const float t = s * 0.16f;
        canvas.Line({c.x + s * 0.4f, c.y - s * 0.35f}, {c.x + s * 0.4f, c.y + s * 0.12f}, t, white);
        canvas.Line({c.x + s * 0.4f, c.y + s * 0.12f}, {c.x - s * 0.1f, c.y + s * 0.12f}, t, white);
        canvas.Head({c.x - s * 0.5f, c.y + s * 0.12f}, -1, 0, s * 0.36f, white);
    } else if (label == "<shift>") {
        canvas.Head({c.x, c.y - s * 0.5f}, 0, -1, s * 0.5f, white);
        canvas.Box({c.x, c.y + s * 0.2f}, s * 0.2f, s * 0.26f, 0, white);
    } else {
        Text(canvas, label, c, width, height, white);
    }
}

inline void Key(Canvas& canvas, std::string_view label, Point c, float halfWidth, float halfHeight) {
    const float s = std::min(halfWidth, halfHeight);
    canvas.Box(c, halfWidth, halfHeight, s * 0.34f, false);
    canvas.Box(c, halfWidth - s * 0.13f, halfHeight - s * 0.13f, s * 0.24f, true);
    KeyFace(canvas, label, c, (halfWidth - s * 0.36f) * 2, (halfHeight - s * 0.42f) * 2, false);
}

inline void Mouse(Canvas& canvas, Point c, float halfWidth, float halfHeight, std::string_view part) {
    const float line = halfWidth * 0.14f, split = c.y - halfHeight * 0.1f;
    canvas.Box(c, halfWidth, halfHeight, halfWidth * 0.95f, true);
    canvas.Box(c, halfWidth - line, halfHeight - line, halfWidth * 0.82f, false);
    // The pressed button is white.
    const float inner = halfWidth - line * 2, top = halfHeight - line * 2, corner = halfWidth * 0.68f;
    if (part == "left" || part == "right") {
        const float side = part == "left" ? -1.0f : 1.0f;
        canvas.Fill(true, [=](Point p) {
            const float dx = std::fabs(p.x - c.x) - inner + corner, dy = std::fabs(p.y - c.y) - top + corner;
            const float body = std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - corner;
            return std::max({body, p.y - split + line / 2, line / 2 - (p.x - c.x) * side});
        });
    } else {
        canvas.Line({c.x, c.y - halfHeight + line}, {c.x, split}, line * 0.8f, true);
    }
    canvas.Line({c.x - inner, split}, {c.x + inner, split}, line * 0.8f, true);
    if (part == "middle") canvas.Box({c.x, c.y - halfHeight * 0.5f}, halfWidth * 0.26f, halfHeight * 0.24f, halfWidth * 0.2f, true);
    if (part == "4" || part == "5") Text(canvas, part, {c.x, c.y + halfHeight * 0.4f}, halfWidth, halfHeight * 0.55f, true);
}

inline void Stick(Canvas& canvas, Point c, float radius, std::string_view label) {
    canvas.Disc(c, radius, true);
    canvas.Disc(c, radius * 0.87f, false);
    canvas.Disc(c, radius * 0.7f, true);
    canvas.Disc(c, radius * 0.6f, false);
    Text(canvas, label, c, radius * 0.66f, radius * 0.7f, true);
}

inline void Pad(Canvas& canvas, Point c, float r, std::string_view name) {
    if (name.starts_with("dp")) {
        const auto cross = [&](float grow, bool white) {
            canvas.Box(c, r * 0.36f + grow, r * 0.98f + grow, r * 0.08f, white);
            canvas.Box(c, r * 0.98f + grow, r * 0.36f + grow, r * 0.08f, white);
        };
        cross(0, true);
        cross(-r * 0.14f, false);
        const auto arm = [&](char d) {
            const float x = d == 'l' ? -1.0f : d == 'r' ? 1.0f : 0.0f, y = d == 'u' ? -1.0f : d == 'd' ? 1.0f : 0.0f;
            canvas.Box({c.x + x * r * 0.54f, c.y + y * r * 0.54f}, r * (x != 0 ? 0.24f : 0.13f), r * (y != 0 ? 0.24f : 0.13f), 0, true);
        };
        for (const char d : name.substr(2)) arm(d);
        return;
    }
    if (name == "cross" || name == "circle" || name == "square" || name == "triangle" || name.size() == 1) {
        canvas.Disc(c, r * 0.99f, true);
        canvas.Disc(c, r * 0.85f, false);
        const float t = r * 0.17f, e = r * 0.36f;
        const auto polygon = [&](std::initializer_list<Point> points) {
            for (auto a = points.begin(); a != points.end(); ++a) {
                const auto b = a + 1 == points.end() ? points.begin() : a + 1;
                canvas.Line({c.x + a->x, c.y + a->y}, {c.x + b->x, c.y + b->y}, t, true);
            }
        };
        if (name == "cross") {
            canvas.Line({c.x - e, c.y - e}, {c.x + e, c.y + e}, t, true);
            canvas.Line({c.x - e, c.y + e}, {c.x + e, c.y - e}, t, true);
        } else if (name == "circle") {
            canvas.Disc(c, r * 0.52f, true);
            canvas.Disc(c, r * 0.35f, false);
        } else if (name == "square") {
            polygon({{-e, -e}, {e, -e}, {e, e}, {-e, e}});
        } else if (name == "triangle") {
            polygon({{0, -r * 0.48f}, {r * 0.44f, r * 0.28f}, {-r * 0.44f, r * 0.28f}});
        } else {
            Text(canvas, name, c, r * 0.95f, r * 0.95f, true);
        }
        return;
    }
    // Shoulder buttons, triggers and the small ones in the middle.
    canvas.Box(c, r * 0.99f, r * 0.7f, r * 0.34f, true);
    canvas.Box(c, r * 0.85f, r * 0.56f, r * 0.24f, false);
    if (name == "start") {
        for (const float y : {-0.26f, 0.0f, 0.26f}) canvas.Line({c.x - r * 0.38f, c.y + y * r}, {c.x + r * 0.38f, c.y + y * r}, r * 0.13f, true);
    } else if (name == "back") {
        canvas.Box({c.x - r * 0.14f, c.y - r * 0.1f}, r * 0.34f, r * 0.24f, r * 0.05f, true);
        canvas.Box({c.x + r * 0.14f, c.y + r * 0.1f}, r * 0.42f, r * 0.32f, r * 0.05f, false);
        canvas.Box({c.x + r * 0.14f, c.y + r * 0.1f}, r * 0.34f, r * 0.24f, r * 0.05f, true);
    } else {
        Text(canvas, name, c, r * 1.3f, r * 0.68f, true);
    }
}

} // namespace Draw

// `symbol` is "pad:A", "pad:cross", "pad:RT", "pad:dpud" (cross with up and down marked), "stick:L", "key:E", "key:<space>",
// "keys:W,A,S,D" (up, left, down, right), "pair:<up>,<down>", "mouse:left" or "mouse:move". Nothing is drawn for anything else.
inline Picture DrawSymbol(std::string_view symbol, int width, int height) {
    Draw::Canvas canvas(width, height);
    if (height > width * 2) {
        // In place of the whole Wii Remote or Nunchuk. The game draws a white trail behind it, so a small symbol would get
        // lost: a plate of the same size carries the symbol. The game moves and turns it the way to swing, so it has no arrows.
        const float w = width / 2.0f, h = height / 2.0f;
        canvas.Box({w, h}, w, h, w * 0.5f, false);
        canvas.Box({w, h}, w * 0.93f, h - w * 0.07f, w * 0.44f, true);
        canvas.Box({w, h}, w * 0.8f, h - w * 0.2f, w * 0.34f, false);
        const int inner = static_cast<int>(width * 0.78f);
        canvas.Place(DrawSymbol(symbol, inner, inner * 3 / 2), (width - inner) / 2, (height - inner * 3 / 2) / 2);
        return canvas.Take();
    }
    const size_t colon = symbol.find(':');
    const std::string_view kind = symbol.substr(0, colon), name = colon == std::string_view::npos ? std::string_view{} : symbol.substr(colon + 1);
    const Draw::Point c{width / 2.0f, height / 2.0f};
    const float r = std::min(width, height) / 2.0f;
    if (kind == "pad") Draw::Pad(canvas, c, r, name);
    if (kind == "stick") Draw::Stick(canvas, c, r * 0.99f, name);
    if (kind == "key") {
        const bool wide = !name.starts_with("<") && name.size() > 2;
        Draw::Key(canvas, name, c, r * 0.98f, r * (wide ? 0.74f : 0.94f));
    }
    if (kind == "keys") {
        std::string_view rest = name;
        const float half = r * 0.325f;
        for (const Draw::Point at : {Draw::Point{0, -1}, Draw::Point{-2, 1}, Draw::Point{0, 1}, Draw::Point{2, 1}}) {
            const size_t comma = rest.find(',');
            Draw::Key(canvas, rest.substr(0, comma), {c.x + at.x * half, c.y + at.y * half}, half, half);
            rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
        }
    }
    if (kind == "pair") { // two keys side by side
        const size_t comma = name.find(',');
        Draw::Key(canvas, name.substr(0, comma), {c.x - r * 0.5f, c.y}, r * 0.49f, r * 0.6f);
        if (comma != std::string_view::npos) Draw::Key(canvas, name.substr(comma + 1), {c.x + r * 0.5f, c.y}, r * 0.49f, r * 0.6f);
    }
    if (kind == "mouse") {
        const float h = std::min(height / 2.0f * 0.99f, r * 1.4f);
        Draw::Mouse(canvas, c, std::min(r * 0.99f, h * 0.72f), h, name); // "move" marks no button
    }
    return canvas.Take();
}

} // namespace Prompts
