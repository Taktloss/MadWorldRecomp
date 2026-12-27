#include "audio_backend.h"

#include "runtime_log.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>

namespace {
// WIICOMPILED_AUDIO_TRACE=1: reports every time the device asked for more than was queued.
std::atomic<uint64_t> g_lastPushNs{0};

void SDLCALL TraceOutput(void*, SDL_AudioStream* stream, int missing, int total) {
    static bool dry = true;
    const bool nowDry = missing > 0;
    if (nowDry && !dry) {
        RT_LOG(RT_TAG_AUDIO) << "queue ran dry at " << SDL_GetTicks() << " ms: " << missing << " of " << total << " bytes missing, "
                             << SDL_GetAudioStreamQueued(stream) << " queued, last block " << (SDL_GetTicksNS() - g_lastPushNs) / 1000 << " us ago" << std::endl;
    }
    dry = nowDry;
}
} // namespace

AudioBackend& AudioBackend::Instance() {
    static AudioBackend instance;
    return instance;
}

float AudioBackend::EffectiveGainLocked() const {
    return m_muted || m_silenced ? 0.0f : m_masterVolume;
}

float AudioBackend::Gain() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return EffectiveGainLocked();
}

void AudioBackend::ApplyGainLocked() {
    if (m_stream && !SDL_SetAudioStreamGain(m_stream, EffectiveGainLocked())) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_SetAudioStreamGain failed: " << SDL_GetError() << std::endl;
    }
}

void AudioBackend::SetMasterVolume(float volume) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_masterVolume = std::clamp(volume, 0.0f, 1.0f);
    ApplyGainLocked();
}

void AudioBackend::SetMuted(bool muted) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_muted = muted;
    ApplyGainLocked();
}

void AudioBackend::SetSilenced(bool silenced) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_silenced = silenced;
    ApplyGainLocked();
}

bool AudioBackend::EnsureInitializedLocked(uint32_t sampleRate, uint32_t channels) {
    if (m_stream && m_initialized && m_sampleRate == sampleRate && m_channels == channels) {
        return true;
    }

    if (m_stream) {
        SDL_DestroyAudioStream(m_stream);
        m_stream = nullptr;
    }

    m_initialized = false;
    m_sampleRate = 0;
    m_channels = 0;
    m_spec = {};

    if (!m_audioSubsystemReady) {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            RT_LOG(RT_TAG_AUDIO) << "SDL_InitSubSystem(SDL_INIT_AUDIO) failed: " << SDL_GetError() << std::endl;
            return false;
        }
        m_audioSubsystemReady = true;
    }

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16LE;
    spec.channels = static_cast<int>(channels);
    spec.freq = static_cast<int>(sampleRate);

    SDL_AudioStream* stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!stream) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_OpenAudioDeviceStream failed: " << SDL_GetError() << std::endl;
        return false;
    }

    if (const char* trace = std::getenv("WIICOMPILED_AUDIO_TRACE"); trace && *trace == '1') {
        SDL_SetAudioStreamGetCallback(stream, TraceOutput, nullptr);
    }

    if (!SDL_ResumeAudioStreamDevice(stream)) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_ResumeAudioStreamDevice failed: " << SDL_GetError() << std::endl;
        SDL_DestroyAudioStream(stream);
        return false;
    }

    if (!SDL_SetAudioStreamGain(stream, EffectiveGainLocked())) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_SetAudioStreamGain failed: " << SDL_GetError() << std::endl;
        SDL_DestroyAudioStream(stream);
        return false;
    }

    m_stream = stream;
    m_control = {};
    m_speed = 1.0;
    m_spec = spec;
    m_sampleRate = sampleRate;
    m_channels = channels;
    m_initialized = true;
    return true;
}

bool AudioBackend::Init(uint32_t sampleRate, uint32_t channels) {
    std::lock_guard<std::mutex> lock(m_mutex);
    return EnsureInitializedLocked(sampleRate, channels);
}

void AudioBackend::Shutdown() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_stream) {
        SDL_DestroyAudioStream(m_stream);
        m_stream = nullptr;
    }
    if (m_audioSubsystemReady) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_audioSubsystemReady = false;
    }
    m_initialized = false;
    m_sampleRate = 0;
    m_channels = 0;
    m_spec = {};
    m_reportedDroppedBlock = false;
    m_convertBuffer.clear();
}

bool AudioBackend::PrepareBlockLocked(int incomingBytes) {
    const int queued = SDL_GetAudioStreamQueued(m_stream);
    if (queued < 0) {
        return true;
    }
    const double bytesPerMs = static_cast<double>(m_spec.freq) * m_spec.channels * sizeof(int16_t) / 1000.0;
    g_lastPushNs = SDL_GetTicksNS();
    const auto step = m_control.OnBlock(static_cast<double>(g_lastPushNs) / 1e6, queued / bytesPerMs, incomingBytes / bytesPerMs);
    if (step.silenceMs > 0.0) {
        const size_t frames = static_cast<size_t>(step.silenceMs * m_spec.freq / 1000.0);
        const std::vector<int16_t> silence(frames * static_cast<size_t>(m_spec.channels));
        SDL_PutAudioStreamData(m_stream, silence.data(), static_cast<int>(silence.size() * sizeof(int16_t)));
    }
    if (std::abs(step.speed - m_speed) > 0.0002) {
        m_speed = step.speed;
        SDL_SetAudioStreamFrequencyRatio(m_stream, static_cast<float>(m_speed));
    }
    // Match Dolphin's FIFO overflow behavior: keep what is queued and discard the new block.
    // A drop is audible; report the first one so it is not invisible.
    if (step.drop && !m_reportedDroppedBlock) {
        m_reportedDroppedBlock = true;
        RT_LOG(RT_TAG_AUDIO) << "output queue full (" << queued << " bytes); dropping blocks to preserve continuity" << std::endl;
    }
    return !step.drop;
}

bool AudioBackend::PushWiiAiSamplesBE16(const uint8_t* data, size_t bytes) {
    if (!data || bytes == 0) {
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_initialized || !m_stream) {
        return false;
    }

    const size_t sampleCount = bytes / sizeof(int16_t);
    if (sampleCount == 0) {
        return false;
    }

    if (m_convertBuffer.size() < sampleCount) {
        m_convertBuffer.resize(sampleCount);
    }

    const size_t frameCount = sampleCount / 2;
    for (size_t frame = 0; frame < frameCount; ++frame) {
        const size_t rightOffset = frame * 4;
        const size_t leftOffset = rightOffset + 2;
        const uint16_t right = static_cast<uint16_t>(data[rightOffset]) << 8 |
                               static_cast<uint16_t>(data[rightOffset + 1]);
        const uint16_t left = static_cast<uint16_t>(data[leftOffset]) << 8 |
                              static_cast<uint16_t>(data[leftOffset + 1]);
        m_convertBuffer[frame * 2] = static_cast<int16_t>(left);
        m_convertBuffer[frame * 2 + 1] = static_cast<int16_t>(right);
    }

    const int lenBytes = static_cast<int>(frameCount * 2 * sizeof(int16_t));
    if (!PrepareBlockLocked(lenBytes)) {
        return true;
    }
    if (!SDL_PutAudioStreamData(m_stream, m_convertBuffer.data(), lenBytes)) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_PutAudioStreamData failed: " << SDL_GetError() << std::endl;
        return false;
    }

    return true;
}

bool AudioBackend::PushSamplesLE16(const int16_t* samples, size_t sampleCount) {
    if (!samples || sampleCount == 0) {
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_initialized || !m_stream) {
        return false;
    }

    const int lenBytes = static_cast<int>(sampleCount * sizeof(int16_t));
    if (!PrepareBlockLocked(lenBytes)) {
        return true;
    }
    if (!SDL_PutAudioStreamData(m_stream, samples, lenBytes)) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_PutAudioStreamData failed: " << SDL_GetError() << std::endl;
        return false;
    }

    return true;
}
