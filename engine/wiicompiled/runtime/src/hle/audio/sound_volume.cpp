// MadWorld only: the volume of a sound that has been ordered but not started yet.
//
// Starting a sound only puts an order in a queue; the sound thread takes it out within 3 ms. Once per frame the game
// reads the volume of every sound that plays, fades it with the distance and writes it back (802668E8). For a sound
// still in the queue the library answers 0, and 0 written back keeps the sound silent until it ends. This hit nearly
// every sound while the frame wait kept the sound thread from running (see frame_wait.cpp). Now it is rare, but one
// late wake-up of that thread would still cost a sound.

#include "hle_stubs.h"
#include "memory.h"
#include "ppc_runtime.h"

#include <cstdint>

namespace {
constexpr uint32_t kQueueStart = 0x807184BCu, kQueueWrite = 0x807184C0u, kQueueRead = 0x807184C4u; // pointers
constexpr uint32_t kQueueBytes = 0x9000, kOrderBytes = 0x24; // function, then its arguments
constexpr uint32_t kLibrary = 0x807184C8u, kSoundsAt = 0xDBC, kSoundBytes = 0x1D8, kSoundsBytes = 0x7600;
constexpr uint32_t kStartByNumber = 0x804F831Cu, kStartFromData = 0x804F8348u, kSetVolume = 0x804F8374u;

// What the volume will be once the orders waiting for this sound are carried out; 0 if there are none.
uint32_t OrderedVolume(uint32_t id) {
    const uint32_t start = Memory::Read32(kQueueStart), end = Memory::Read32(kQueueWrite);
    uint32_t order = Memory::Read32(kQueueRead), volume = 0;
    bool started = false;
    for (uint32_t i = 0; order != end && i < kQueueBytes / kOrderBytes; ++i) {
        const uint32_t function = Memory::Read32(order);
        if (Memory::Read32(order + 4) == id || id == 0xFFFFFFFFu) {
            if (function == kStartByNumber || function == kStartFromData) {
                volume = Memory::Read32(order + (function == kStartByNumber ? 0x14 : 0x10));
                started = true;
            } else if (function == kSetVolume && started && Memory::Read32(order + 0xC) == 0) {
                volume = Memory::Read32(order + 8);
            }
        }
        order += kOrderBytes;
        if (order >= start + kQueueBytes) order = start;
    }
    return volume;
}
} // namespace

// 804F969C: volume of a sound, or with what == 1 how long it still fades.
extern "C" uint32_t SoundVolume_MadWorld(uint32_t, uint32_t id, uint32_t what) {
    const uint32_t sounds = Memory::Read32(Memory::Read32(kLibrary) + kSoundsAt);
    for (uint32_t sound = sounds; sound < sounds + kSoundsBytes; sound += kSoundBytes) {
        if (Memory::Read32(sound + 4) == 0 || (id != 0xFFFFFFFFu && Memory::Read32(sound + 0x16C) != id)) continue;
        if (what == 1) return Memory::Read32(sound + 0xB8);
        return static_cast<uint32_t>(static_cast<int32_t>(Memory::Read32(sound + 0xB0)) >> 12);
    }
    return what == 1 ? 0 : OrderedVolume(id);
}
PPC_NATIVE_OVERRIDE(F04F969C, SoundVolume_MadWorld, uint32_t, (uint32_t library, uint32_t id, uint32_t what), (library, id, what));
