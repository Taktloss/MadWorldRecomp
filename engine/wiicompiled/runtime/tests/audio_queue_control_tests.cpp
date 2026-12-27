// Simulates game and output device: how often does the queue run dry?
#include "audio_queue_control.h"

#include <cmath>
#include <cstdio>
#include <functional>

namespace {
struct Result { int gaps = 0, drops = 0; double level = 0, highest = 0, silence = 0; };

// frameMs(i): when the game serves its sound blocks next. device: speed of the device clock.
Result Run(double seconds, double device, const std::function<double(int)>& frameMs, bool control = true) {
    constexpr double kBlock = 3.0, kPeriod = 21.333;
    AudioQueueControl queue;
    Result r;
    double level = 0, owed = 0, speed = 1, nextServe = 0, nextTake = 5, lastServe = 0;
    int frame = 0;
    bool started = false;
    for (double t = 0; t < seconds * 1000; t += 0.25) {
        if (t >= nextServe) {
            owed = std::min(owed + t - lastServe, 100.0);
            lastServe = t;
            for (; owed >= kBlock; owed -= kBlock) {
                const auto step = control ? queue.OnBlock(t, level, kBlock) : AudioQueueControl::Step{};
                if (started) r.silence += step.silenceMs;
                started = true;
                level += step.silenceMs;
                if (step.drop) ++r.drops; else level += kBlock;
                speed = step.speed;
            }
            nextServe = t + frameMs(frame++);
        }
        if (t >= nextTake) {
            const double want = kPeriod * speed;
            if (started && level < want) ++r.gaps;
            level = std::max(0.0, level - want);
            nextTake += kPeriod / device;
        }
        r.highest = std::max(r.highest, level);
    }
    r.level = level;
    return r;
}
int failed = 0;
void Check(bool ok, const char* what, const Result& r) {
    std::printf("%s: %s (gaps %d, dropped %d, end %.0f ms, highest %.0f ms, extra silence %.0f ms)\n", ok ? "ok" : "FAILED", what, r.gaps, r.drops, r.level, r.highest, r.silence);
    failed += !ok;
}
} // namespace

int main() {
    const auto steady = [](int) { return 3.0; };
    const auto busy = [](int i) { return i % 2 ? 30.0 : 3.3; };
    auto r = Run(120, 1.0, busy, false);
    Check(r.gaps > 0, "without control busy frames leave gaps (the test sees them)", r);
    r = Run(120, 1.0, steady); Check(!r.gaps && !r.drops, "even load", r);
    r = Run(120, 1.0, busy); Check(!r.gaps && !r.drops, "30 ms without service in every frame", r);
    r = Run(600, 1.001, busy); Check(!r.gaps && !r.drops, "device clock 0.1 % fast, 10 minutes", r);
    r = Run(600, 0.999, busy); Check(!r.gaps && !r.drops && r.highest < 110, "device clock 0.1 % slow, 10 minutes", r);
    r = Run(60, 1.0, [](int i) { return i == 3000 ? 90.0 : 3.0; });
    Check(r.gaps <= 3 && !r.drops && r.silence == 0, "a 90 ms stall refills by itself", r);
    r = Run(60, 1.0, [](int i) { return i == 3000 ? 2000.0 : 3.0; });
    Check(!r.drops && r.level > 30 && r.highest < 200, "after a 2 s stall the reserve is back", r);
    return failed != 0;
}
