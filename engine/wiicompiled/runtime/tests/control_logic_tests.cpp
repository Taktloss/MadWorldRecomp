// Default bindings, tap to grab, mouse swings and the hand-over from the menu to the game.
#include "control_logic.h"

#include <cstdio>
#include <set>
#include <string>

using namespace Controls;
namespace {
int failed = 0;
void Check(bool ok, const char* what) { std::printf("%s: %s\n", ok ? "ok" : "FAILED", what); failed += !ok; }

// One flick of `distance` counts over `ms`, then rest. Returns the swings as letters.
std::string Flick(MouseSwing& swing, uint64_t& t, float dx, float dy, int ms, int restMs, float sensitivity = 1) {
    std::string result;
    constexpr int kStep = 8;
    for (int at = 0; at < ms + restMs; at += kStep, t += kStep * 1000) {
        const float part = at < ms ? static_cast<float>(kStep) / ms : 0;
        if (const auto v = swing.Update(dx * part, dy * part, t, sensitivity)) result += v->x > 0 ? 'R' : v->x < 0 ? 'L' : v->z > 0 ? 'U' : 'D';
    }
    return result;
}
bool Unique(const char* Action::*field) {
    std::set<std::string> seen;
    for (const Action& a : kActions) {
        std::string text = a.*field;
        while (!text.empty()) {
            const size_t end = text.find(" | ");
            if (!seen.insert(text.substr(0, end)).second) return false;
            text = end == std::string::npos ? "" : text.substr(end + 3);
        }
    }
    return true;
}
} // namespace

int main() {
    Check(Unique(&Action::shown) && Unique(&Action::modern) && Unique(&Action::keyboard), "no input means two things in one layout");

    GrabHold grab;
    int down = 0;
    for (uint64_t t = 1'000'000; t < 3'000'000; t += 5'000) down += (grab.Update(t < 1'050'000 ? kGrab : 0, t) & RemoteButton::A) != 0;
    Check(down * 5 >= 300 && down * 5 <= 450, "a tap on grab holds A for more than 8 game steps");
    down = 0;
    for (uint64_t t = 4'000'000; t < 7'000'000; t += 5'000) down += (grab.Update(t < 6'000'000 ? kGrab : 0, t) & RemoteButton::A) != 0;
    Check(down * 5 >= 1990 && down * 5 <= 2010, "held, it lasts as long as the button");
    Check(grab.Update(kZ, 9'000'000) == kZ, "other controls pass");

    ReleaseGate gate;
    gate.Update(RemoteButton::A, true);
    Check(gate.Update(RemoteButton::A | kZ, false) == 0, "what closed the menu does not reach the game");
    gate.Update(0, false);
    Check(gate.Update(RemoteButton::A, false) == RemoteButton::A, "after letting go it works again");

    MouseSwing swing;
    uint64_t t = 1'000'000;
    Check(Flick(swing, t, 400, 30, 60, 300) == "R", "one flick to the right is one swing");
    Check(Flick(swing, t, 0, -400, 60, 300) == "U", "up");
    Check(Flick(swing, t, -900, 0, 250, 300) == "L", "a long sweep is still one swing");
    Check(Flick(swing, t, 0, 100, 60, 300).empty(), "small movements do nothing");
    Check(Flick(swing, t, 300, 0, 1500, 300).empty(), "slow movements do nothing");
    Check(Flick(swing, t, 0, 100, 60, 300, 2) == "D", "sensitivity");
    std::string shake;
    for (int i = 0; i < 6; ++i) shake += Flick(swing, t, i % 2 ? -400 : 400, 0, 64, 0);
    Check(shake == "RLRLRL", "shaking gives a swing each way");

    Check(MenuControls({.padSouth = true, .down = true}) == (RemoteButton::A | RemoteButton::Down), "menu keys");
    return failed != 0;
}
