// Draws every button symbol and checks that something sensible comes out. Prints one line per failure.
#include "prompt_glyphs.h"
#include <cstdio>
#include <set>

int main() {
    int failed = 0;
    const auto check = [&](bool ok, const char* what, const std::string& symbol) { if (!ok) { ++failed; std::printf("FAIL %s: %s\n", what, symbol.c_str()); } };
    const auto opaque = [](const Prompts::Picture& p) { size_t n = 0; for (size_t i = 3; i < p.rgba.size(); i += 4) n += p.rgba[i] > 200; return n; };
    std::vector<std::string> symbols{"pad:cross", "pad:circle", "pad:square", "pad:triangle", "pad:LB", "pad:RT", "pad:start", "pad:back",
        "pad:dp", "pad:dpud", "pad:dpu", "stick:L", "stick:R", "mouse:left", "mouse:right", "mouse:middle", "mouse:4", "mouse:5", "mouse:move",
        "key:<up>", "key:<down>", "key:<left>", "key:<right>", "key:<space>", "key:<enter>", "key:<shift>", "key:STRG", "keys:W,A,S,D", "pair:<up>,<down>"};
    for (char c = 'A'; c <= 'Z'; ++c) symbols.push_back(std::string("key:") + c);
    for (char c = '0'; c <= '9'; ++c) if (c != '0') symbols.push_back(std::string("key:") + c); // 0 looks like O
    std::set<std::vector<uint8_t>> seen;
    for (const auto& s : symbols) {
        const auto small = Prompts::DrawSymbol(s, 56, 56), plate = Prompts::DrawSymbol(s, 92, 308);
        check(opaque(small) > 56 * 56 / 8, "nearly empty", s);
        check(seen.insert(small.rgba).second, "looks like another one", s);
        check(small.rgba[3] < 128, "corner is not transparent", s);
        // The plate has to hide the white trail behind the Wii Remote it replaces.
        check(opaque(plate) > 92 * 308 * 9 / 10, "plate has holes", s);
        check(plate.rgba != Prompts::DrawSymbol("", 92, 308).rgba, "plate without symbol", s);
    }
    check(opaque(Prompts::DrawSymbol("nonsense", 56, 56)) == 0, "unknown symbol draws something", "nonsense");
    std::printf("%zu symbols, %d failed\n", symbols.size(), failed);
    return failed != 0;
}
