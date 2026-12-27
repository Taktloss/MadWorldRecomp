// The game's texts name the Wii's buttons ("Press the A Button"). With another device the words are replaced by one
// extra character: the symbol of the button that does it there. This works the same in all languages.

#include "hle_stubs.h"
#include "memory.h"
#include "ppc_runtime.h"
#include "prompts.h"
#include "runtime_log.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <vector>

extern "C" uint32_t g_dvdFstReservedBase;
extern "C" uint32_t g_dvdFstReservedSize;

namespace {
using Prompts::Slot;

struct Place {
    uint64_t text; // FNV-1a of the message as it is on the disc
    uint16_t start, length;
    Slot slot;
    bool brokenLine;
    uint16_t x, y; // of the symbol in the font's sheet
    std::array<uint16_t, 24> words{}; // to put before the symbol, ends with 0: a button is pressed, not swung
};
constexpr Place kPlaces[] = {
#define TEXT_PROMPT(text, start, length, slot, brokenLine, x, y) {text, start, length, Slot::slot, brokenLine, x, y},
#define TEXT_PHRASE(text, start, length, slot, x, y, ...) {text, start, length, Slot::slot, false, x, y, {__VA_ARGS__}},
#include "text_prompts.inc"
#undef TEXT_PHRASE
#undef TEXT_PROMPT
};

constexpr uint32_t kFonts = 0x806A4170u;
constexpr uint32_t kMessageTables = 0x806A41A8u;
constexpr uint32_t kRoomGlyphs = kFonts + 0x1Cu; // the room's font: 8 bytes into the file, entries of 20 bytes
constexpr uint32_t kRoomSizes = kFonts + 0x20u;  // its size table: 12 bytes of header, entries of 12 bytes
constexpr uint32_t kGlyphHeader = 8, kSizeHeader = 12;
constexpr uint16_t kNewline = 0x8000, kFirstGlyph = 0x1000;

// Guest memory for the longer font tables and the changed texts: the unused end of the DVD directory's reservation.
constexpr uint32_t kTextBytes = 512, kTexts = 24, kTableBytes = 0x4000;
constexpr uint32_t kReserved = kTableBytes + kTextBytes * kTexts;
uint32_t Reserved() {
    static const uint32_t base = [] {
        if (g_dvdFstReservedBase == 0 || g_dvdFstReservedSize < 2 * kReserved) return 0u;
        return g_dvdFstReservedBase + g_dvdFstReservedSize - kReserved;
    }();
    return base;
}

uint64_t Hash(uint32_t text, uint32_t bytes) {
    uint64_t value = 0xCBF29CE484222325ull;
    for (uint32_t i = 0; i < bytes; ++i) value = (value ^ Memory::Read8(text + i)) * 0x100000001B3ull;
    return value;
}

// The code of a symbol, appended to a copy of the room's font tables; 0 if that is not possible.
uint16_t SymbolCode(const Place& place) {
    static uint32_t count = 0; // characters in the copy
    static uint32_t width = 0, height = 0;
    static std::vector<Slot> added;
    const uint32_t glyphCopy = Reserved(), sizeCopy = glyphCopy + kTableBytes * 5 / 8;
    const uint32_t capacity = (kTableBytes * 5 / 8 - kGlyphHeader) / 20;
    if (Memory::Read32(kRoomGlyphs) != glyphCopy) { // another room's font
        const uint32_t glyphs = Memory::Read32(kRoomGlyphs), sizes = Memory::Read32(kRoomSizes);
        if (glyphs == 0 || sizes == 0) return 0;
        const uint32_t font = glyphs - kGlyphHeader;
        const uint32_t texture = font + Memory::Read32(font + 4);
        count = Memory::Read32(sizes);
        if (count + 16 > capacity || Memory::Read32(font + 8) != count || Memory::Read32(texture) != 0x0020AF30u) {
            RT_LOGF(RT_TAG_HLE, "text prompts: unknown font at 0x%08X\n", font);
            return 0;
        }
        // Once the game has loaded a texture file, its offsets are addresses.
        const auto follow = [&](uint32_t at) {
            const uint32_t target = Memory::Read32(at);
            return target >= 0x80000000u ? target : texture + target;
        };
        const uint32_t image = follow(follow(texture + 8));
        height = Memory::Read16(image);
        width = Memory::Read16(image + 2);
        for (uint32_t i = 0; i < kGlyphHeader + count * 20; i += 4) Memory::Write32(glyphCopy + i, Memory::Read32(glyphs + i));
        for (uint32_t i = 0; i < kSizeHeader + count * 12; i += 4) Memory::Write32(sizeCopy + i, Memory::Read32(sizes + i));
        added.clear();
        Memory::Write32(kRoomGlyphs, glyphCopy);
        Memory::Write32(kRoomSizes, sizeCopy);
    }
    const auto known = std::find(added.begin(), added.end(), place.slot);
    const uint32_t index = count + static_cast<uint32_t>(known - added.begin());
    if (known == added.end()) {
        if (index >= capacity) return 0;
        const uint32_t glyph = glyphCopy + 4 + index * 20, size = sizeCopy + kSizeHeader + index * 12;
        const float cell = Prompts::kTextCell;
        Memory::Write32(glyph, index << 16);
        Memory::Write32(glyph + 4, std::bit_cast<uint32_t>(static_cast<float>(place.x / static_cast<float>(width))));
        Memory::Write32(glyph + 8, std::bit_cast<uint32_t>(static_cast<float>(place.y / static_cast<float>(height))));
        Memory::Write32(glyph + 12, std::bit_cast<uint32_t>(static_cast<float>((place.x + cell) / width)));
        Memory::Write32(glyph + 16, std::bit_cast<uint32_t>(static_cast<float>((place.y + cell) / height)));
        Memory::Write32(size, index << 16);
        Memory::Write32(size + 4, std::bit_cast<uint32_t>(cell));
        Memory::Write32(size + 8, std::bit_cast<uint32_t>(cell));
        added.push_back(place.slot);
    }
    return static_cast<uint16_t>(kFirstGlyph + index);
}

// The changed text, or `text` itself. `codes` is its length.
uint32_t WithSymbols(uint32_t text, uint32_t& codes) {
    if (Prompts::TextsNameTheWii() || Reserved() == 0 || codes * 2 > kTextBytes) return text;
    const uint64_t hash = Hash(text, codes * 2);
    std::vector<uint16_t> changed;
    uint32_t next = 0;
    for (const Place& place : kPlaces) { // a message's places follow each other in text order
        if (place.text != hash || place.start < next || place.start + place.length > codes) continue;
        const uint16_t symbol = SymbolCode(place);
        if (symbol == 0) return text;
        for (; next < place.start; ++next) changed.push_back(Memory::Read16(text + next * 2));
        if (place.brokenLine) changed.push_back(kNewline);
        for (const uint16_t code : place.words) if (code != 0) changed.push_back(code);
        changed.push_back(symbol);
        next += place.length;
    }
    if (changed.empty()) return text;
    for (; next < codes; ++next) changed.push_back(Memory::Read16(text + next * 2));
    static uint32_t turn = 0;
    const uint32_t copy = Reserved() + kTableBytes + kTextBytes * (turn++ % kTexts);
    for (uint32_t i = 0; i < changed.size(); ++i) Memory::Write16(copy + i * 2, changed[i]);
    codes = static_cast<uint32_t>(changed.size());
    return copy;
}
} // namespace

// MadWorld 0x80183F68: looks up the text of a message window and its length. Same as the original, except for the symbols.
extern "C" void FindMessageText_MadWorld(CpuContext* cpu)
{
    const uint32_t window = cpu->gpr[3];
    const uint32_t bank = std::min(Memory::Read32(window + 0x1Cu), 2u); // common, room, cutscene
    const uint32_t number = Memory::Read32(window + 0x20u) & 0xFFFFu;
    const uint32_t table = Memory::Read32(kMessageTables + 8u + bank * 4u);
    if (table != 0) {
        const uint32_t entry = table + 8u + number * 12u;
        uint32_t text = table + Memory::Read32(entry + 4u);
        if (static_cast<int32_t>(Memory::Read32(table)) > static_cast<int32_t>(number)) {
            uint32_t codes = Memory::Read32(entry + 8u) / 2u;
            // WIICOMPILED_TEXT_TRACE=1: the number of every new message of the room.
            static const bool trace = [] { const char* value = std::getenv("WIICOMPILED_TEXT_TRACE"); return value != nullptr && *value == '1'; }();
            static uint32_t traced = 0xFFFFFFFFu;
            if (trace && bank == 1 && number != traced) {
                RT_LOGF(RT_TAG_HLE, "message %u\n", number);
                traced = number;
            }
            if (bank == 1) text = WithSymbols(text, codes);
            Memory::Write32(window + 0x2Cu, codes);
        }
        Memory::Write32(window + 0x10u, text);
    }
    if (bank == 2) Memory::Write32(window + 0x78u, Memory::Read32(kFonts + 0x28u));
    cpu->gpr[3] = 1;
}
PPC_NATIVE_OVERRIDE_VOID(F0183F68, FindMessageText_MadWorld, (CpuContext* ctx), (ctx));
