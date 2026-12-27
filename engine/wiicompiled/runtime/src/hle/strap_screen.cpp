#include "hle_stubs.h"
#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_config.h"

#include <cstdint>
#include <cstdlib>
#include <initializer_list>

namespace {

constexpr uint32_t kPad = 0x80698AF8u;
constexpr uint32_t kFrameTimer = 0x8060BCE4u;
constexpr uint32_t kResetFlags = 0x806A412Cu; // two words: reset and power button

uint32_t Call(CpuContext* cpu, uint32_t function, std::initializer_list<uint32_t> arguments = {})
{
    uint32_t index = 3;
    for (const uint32_t argument : arguments) cpu->gpr[index++] = argument;
    InvokeIndirectCpu(function, cpu);
    return cpu->gpr[3];
}

void EndPicture(CpuContext* cpu)
{
    Call(cpu, 0x8011F20Cu, {kFrameTimer});
    Call(cpu, 0x8025BE30u);
    Call(cpu, 0x8026F2ACu);
}

bool SkipStrapScreen()
{
    const char* value = std::getenv("WIICOMPILED_SKIP_STRAP");
    return value != nullptr && *value != '\0' ? *value != '0' : RuntimeConfigFile::SkipStrapScreen();
}

void ShowStrapScreen(CpuContext* cpu)
{
    // The stack frame of the original: two colours, then the two pictures that take turns, then the loaded file.
    const uint32_t frame = cpu->gpr[1];
    const uint32_t secondColor = frame + 8, firstColor = frame + 0xC;
    const uint32_t firstPicture = frame + 0x10, secondPicture = frame + 0x30;
    const uint32_t firstAlpha = firstColor + 3, secondAlpha = secondColor + 3;

    Memory::Write32(frame + 0x50, 0);
    Call(cpu, 0x8021FAF0u, {firstPicture});
    Memory::Write32(firstColor, Memory::Read32(0x80568F90u));
    Memory::Write32(secondColor, Memory::Read32(0x80568F94u));

    enum { FadeIn, Second, First, FadeOut, Done } state = FadeIn;
    int shown = -1; // steps since the last change of picture
    int total = 0;
    uint32_t fading = 0;
    const auto leave = [&] {
        fading = Memory::Read8(firstAlpha) == 0xFF ? firstAlpha : secondAlpha;
        state = FadeOut;
    };
    const auto change = [&] {
        const bool second = state != Second;
        shown = 0;
        Memory::Write8(firstAlpha, second ? 0 : 0xFF);
        Memory::Write8(secondAlpha, second ? 0xFF : 0);
        state = second ? Second : First;
    };

    for (;;) {
        Call(cpu, 0x803719C4u);
        Call(cpu, 0x80374434u);
        bool last = false;
        switch (state) {
        case FadeIn:
            if (const uint32_t alpha = Memory::Read8(firstAlpha); alpha < 0xFF) {
                Memory::Write8(firstAlpha, static_cast<uint8_t>(alpha + 0x11 < 0xFF ? alpha + 0x11 : 0xFF));
                if (alpha + 0x11 >= 0xFF) shown = 0;
            }
            if (shown >= 0) {
                ++total;
                if (++shown > 150) change();
            }
            break;
        case Second:
            ++shown;
            if (++total >= 600) {
                leave();
                break;
            }
            if (shown > 150) change();
            break;
        case First:
            ++total;
            if (++shown > 150) change();
            break;
        case FadeOut: {
            const uint32_t alpha = Memory::Read8(fading);
            Memory::Write8(fading, static_cast<uint8_t>(alpha > 0x11 ? alpha - 0x11 : 0));
            if (alpha <= 0x11) state = Done;
            break;
        }
        case Done:
            last = true;
            break;
        }
        const uint32_t buttons = Memory::Read32(kPad + 4);
        if (state <= First && total > 30 && buttons != 0 && (buttons & 0x100u) == 0) leave();

        Call(cpu, 0x8026F7F8u, {secondColor, secondPicture, 0});
        Call(cpu, 0x8026F7F8u, {firstColor, firstPicture, 0});
        if (last || Call(cpu, 0x8011E3CCu) == 0) break;
        Call(cpu, 0x8020EE80u, {kPad});
        Call(cpu, 0x8022021Cu, {0x8069CF30u});
        Call(cpu, 0x801126D0u);
        if (Call(cpu, 0x8008BC9Cu, {0x80697E10u, 15}) == 0 &&
            (Memory::Read32(kResetFlags) != 0 || Memory::Read32(kResetFlags + 4) != 0)) {
            break;
        }
        EndPicture(cpu);
    }
    Call(cpu, 0x8021FC84u, {firstPicture});
}

} // namespace

// MadWorld 0x8026F4F8: the wrist strap notice before the logos, up to 20 s unless a button is pressed. Skipped by
// default ([video] skip_strap_screen); otherwise the loop runs as in the original.
extern "C" void StrapScreen_MadWorld(CpuContext* cpu)
{
    const uint32_t stack = cpu->gpr[1];
    const uint32_t link = cpu->lr;
    cpu->gpr[1] = stack - 0xA0u;
    Memory::Write32(cpu->gpr[1], stack);

    // With progressive scan the original first waits 50 black pictures for the television.
    if (!SkipStrapScreen()) {
        if ((Call(cpu, 0x80327F78u) & 0xFFu) == 1) {
            Call(cpu, 0x803125BCu, {1});
            for (int i = 0; i < 50; ++i) EndPicture(cpu);
            Call(cpu, 0x803125BCu, {0});
        }
        ShowStrapScreen(cpu);
    }
    cpu->gpr[1] = stack;
    cpu->lr = link;
}
PPC_NATIVE_OVERRIDE_VOID(F026F4F8, StrapScreen_MadWorld, (CpuContext* ctx), (ctx));
