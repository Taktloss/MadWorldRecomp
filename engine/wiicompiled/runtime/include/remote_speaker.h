#pragma once

// The speaker inside the Wii Remote. The game sends it small samples (hits, the chainsaw); the virtual remote plays
// them on the PC's output.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

struct SDL_AudioStream;

namespace Wiimote {

// Registers of the speaker: format (0 ADPCM, 0x40 PCM), rate divider (little-endian), volume.
struct SpeakerFormat {
    bool pcm = false;
    uint32_t rate = 0;
    float volume = 0.0f;
    static SpeakerFormat From(const uint8_t* registers) {
        SpeakerFormat format;
        format.pcm = registers[2] == 0x40;
        const uint32_t divider = registers[3] | (registers[4] << 8);
        format.rate = divider != 0 ? (format.pcm ? 12'000'000u : 6'000'000u) / divider : 0;
        format.volume = std::min(1.0f, registers[5] / (format.pcm ? 255.0f : 127.0f));
        return format;
    }
};

// Yamaha's 4 bit ADPCM, high nibble first, or signed 8 bit samples.
class SpeakerDecoder {
public:
    void Reset() { m_value = 0; m_step = 127; }
    void Decode(const uint8_t* data, size_t size, bool pcm, std::vector<int16_t>& out) {
        for (size_t i = 0; i < size; ++i) {
            if (pcm) {
                out.push_back(static_cast<int16_t>(static_cast<int8_t>(data[i]) * 256));
            } else {
                out.push_back(Nibble(data[i] >> 4));
                out.push_back(Nibble(data[i] & 0x0F));
            }
        }
    }

private:
    int16_t Nibble(int code) {
        static constexpr int kScale[8] = {230, 230, 230, 230, 307, 409, 512, 614};
        const int magnitude = m_step * (2 * (code & 7) + 1) / 8;
        m_value = std::clamp(m_value + ((code & 8) != 0 ? -magnitude : magnitude), -32768, 32767);
        m_step = std::clamp(m_step * kScale[code & 7] / 256, 127, 24576);
        return static_cast<int16_t>(m_value);
    }
    int m_value = 0, m_step = 127;
};

class RemoteSpeaker {
public:
    ~RemoteSpeaker();
    void Play(const uint8_t* data, size_t size, const SpeakerFormat& format, uint64_t nowUs);

private:
    SpeakerDecoder m_decoder;
    std::vector<int16_t> m_samples;
    SDL_AudioStream* m_stream = nullptr;
    uint32_t m_rate = 0;
    uint64_t m_lastUs = 0, m_startUs = 0;
    size_t m_burstBytes = 0;
    int m_peak = 0;
    bool m_failed = false;
};

} // namespace Wiimote
