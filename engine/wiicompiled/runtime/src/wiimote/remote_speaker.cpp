#include "remote_speaker.h"

#include "audio_backend.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <SDL3/SDL_audio.h>

#include <cstdlib>

namespace Wiimote {
namespace {
constexpr uint64_t kNewSoundUs = 100'000; // no data for this long: the next is a new sound
constexpr uint32_t kReserveMs = 40;       // the game sends 7 ms at a time, not evenly
constexpr uint32_t kMostMs = 250;
} // namespace

RemoteSpeaker::~RemoteSpeaker() {
    if (m_stream != nullptr) SDL_DestroyAudioStream(m_stream);
}

void RemoteSpeaker::Play(const uint8_t* data, size_t size, const SpeakerFormat& format, uint64_t nowUs) {
    if (m_failed || format.rate < 1000 || format.rate > 48000 || size == 0) return;
    // WIICOMPILED_AUDIO_TRACE=1: every sound sent to the remote, once it is over.
    static const char* const trace = std::getenv("WIICOMPILED_AUDIO_TRACE");
    const bool fresh = nowUs - m_lastUs > kNewSoundUs;
    if (fresh) {
        if (trace != nullptr && *trace == '1' && m_burstBytes != 0) {
            RT_LOG(RT_TAG_AUDIO) << "remote speaker: " << (m_lastUs - m_startUs) / 1000 << " ms, " << (nowUs - m_startUs) / 1000
                                 << " ms ago, " << m_burstBytes << " bytes, peak " << m_peak << ", " << m_rate << " Hz" << std::endl;
        }
        m_decoder.Reset();
        m_burstBytes = 0;
        m_peak = 0;
        m_startUs = nowUs;
    }
    m_lastUs = nowUs;
    m_burstBytes += size;

    if (m_stream == nullptr || m_rate != format.rate) {
        if (m_stream != nullptr) SDL_DestroyAudioStream(m_stream);
        const SDL_AudioSpec spec{SDL_AUDIO_S16, 1, static_cast<int>(format.rate)};
        m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (m_stream == nullptr || !SDL_ResumeAudioStreamDevice(m_stream)) {
            RT_LOG(RT_TAG_AUDIO) << "remote speaker: no output: " << SDL_GetError() << std::endl;
            m_failed = true;
            return;
        }
        m_rate = format.rate;
        RT_LOG(RT_TAG_AUDIO) << "remote speaker: " << m_rate << " Hz, " << (format.pcm ? "PCM" : "ADPCM") << ", played on the PC's output" << std::endl;
    }
    m_samples.clear();
    const int queued = SDL_GetAudioStreamQueued(m_stream);
    if (queued == 0) m_samples.resize(m_rate * kReserveMs / 1000);
    m_decoder.Decode(data, size, format.pcm, m_samples);
    for (const int16_t sample : m_samples) m_peak = std::max(m_peak, std::abs(static_cast<int>(sample)));
    if (queued > static_cast<int>(m_rate * 2 * kMostMs / 1000)) return;
    SDL_SetAudioStreamGain(m_stream, format.volume * AudioBackend::Instance().Gain() * RuntimeConfigFile::SoundEffectsVolume(1.0f));
    SDL_PutAudioStreamData(m_stream, m_samples.data(), static_cast<int>(m_samples.size() * sizeof(int16_t)));
}

} // namespace Wiimote
