// Native Wii U audio sink.
// The recompiled AX mixer emits 32 kHz stereo blocks. Cafe AX voices are mono,
// so this backend folds each stereo frame to a centred mono stream and feeds a
// looping LPCM16 voice. A short write lead absorbs scheduling jitter.

#include "wiiu_audio.h"

#if defined(__WIIU__)
#include <coreinit/cache.h>
#include <sndcore2/core.h>
#include <sndcore2/device.h>
#include <sndcore2/voice.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace {
constexpr uint32_t kVoiceSamples = 16384;       // 512 ms at 32 kHz
constexpr uint32_t kInitialLeadSamples = 1024;  // 32 ms of queued silence
alignas(0x100) int16_t g_voiceSamples[kVoiceSamples]{};
AXVoice* g_voice = nullptr;
bool g_ownsAx = false;
uint32_t g_write = kInitialLeadSamples;
std::mutex g_audioMutex;

static void flush_samples(uint32_t begin, uint32_t count) {
    if (!count) return;
    const uint32_t first = std::min(count, kVoiceSamples - begin);
    DCFlushRange(g_voiceSamples + begin, first * sizeof(int16_t));
    if (first < count)
        DCFlushRange(g_voiceSamples, (count - first) * sizeof(int16_t));
}
} // namespace

bool wiiu_audio_init() {
    std::lock_guard<std::mutex> lock(g_audioMutex);
    if (g_voice)
        return true;

    if (!AXIsInit()) {
        AXInit();
        g_ownsAx = true;
    }

    std::memset(g_voiceSamples, 0, sizeof(g_voiceSamples));
    DCFlushRange(g_voiceSamples, sizeof(g_voiceSamples));
    g_write = kInitialLeadSamples;

    g_voice = AXAcquireVoice(0x20, nullptr, nullptr);
    if (!g_voice) {
        if (g_ownsAx) AXQuit();
        g_ownsAx = false;
        return false;
    }

    AXVoiceOffsets offsets{};
    offsets.dataType = AX_VOICE_FORMAT_LPCM16;
    offsets.loopingEnabled = AX_VOICE_LOOP_ENABLED;
    offsets.loopOffset = 0;
    offsets.endOffset = kVoiceSamples;
    offsets.currentOffset = 0;
    offsets.data = g_voiceSamples;
    AXSetVoiceOffsets(g_voice, &offsets);
    AXSetVoiceSrcType(g_voice, AX_VOICE_SRC_TYPE_LINEAR);
    const uint32_t axRate = AXGetInputSamplesPerSec();
    if (!axRate) {
        AXFreeVoice(g_voice);
        g_voice = nullptr;
        if (g_ownsAx) AXQuit();
        g_ownsAx = false;
        return false;
    }
    // ax_dsp.cpp emits exactly 96 frames every 3 ms (32 kHz). Match the
    // Cafe AX input rate instead of assuming that 1.0 means 32 kHz.
    const float sourceRatio = 32000.0f / static_cast<float>(axRate);
    AXSetVoiceSrcRatio(g_voice, sourceRatio);

    // Replicate the mono stream to all six TV channels and all four DRC
    // channels. The API consumes one AXVoiceDeviceMixData per output channel,
    // with bus[0] being the main mix bus.
    AXVoiceDeviceMixData mix[6]{};
    for (auto& channel : mix) {
        channel.bus[0].volume = 0x7FFF;
        channel.bus[0].delta = 0;
    }
    AXSetVoiceDeviceMix(g_voice, AX_DEVICE_TYPE_TV, 0, mix);
    AXSetVoiceDeviceMix(g_voice, AX_DEVICE_TYPE_DRC, 0, mix);

    AXVoiceVeData volume{};
    volume.volume = 0x7FFF;
    volume.delta = 0;
    AXSetVoiceVe(g_voice, &volume);
    AXSetVoiceState(g_voice, AX_VOICE_STATE_PLAYING);
    std::atexit(wiiu_audio_shutdown);
    return true;
}

void wiiu_audio_push(const int16_t* input, int frames) {
    if (!input || frames <= 0)
        return;
    if (!wiiu_audio_init())
        return;

    std::lock_guard<std::mutex> lock(g_audioMutex);
    if (!g_voice)
        return;

    const uint32_t read = AXGetVoiceCurrentOffsetEx(g_voice, g_voiceSamples) % kVoiceSamples;
    uint32_t queued = (g_write + kVoiceSamples - read) % kVoiceSamples;

    // If the game stalls long enough for playback to catch the write cursor,
    // re-establish a safe lead instead of replaying stale samples.
    if (queued > kVoiceSamples / 2 ||
        queued + static_cast<uint32_t>(frames) >= kVoiceSamples - 256) {
        g_write = (read + kInitialLeadSamples) % kVoiceSamples;
    }

    const uint32_t count = std::min<uint32_t>(static_cast<uint32_t>(frames), kVoiceSamples - 256);
    for (uint32_t i = 0; i < count; ++i) {
        const int32_t left = input[2 * i];
        const int32_t right = input[2 * i + 1];
        g_voiceSamples[g_write] = static_cast<int16_t>((left + right) / 2);
        g_write = (g_write + 1) % kVoiceSamples;
    }
    const uint32_t begin = (g_write + kVoiceSamples - count) % kVoiceSamples;
    flush_samples(begin, count);
}

void wiiu_audio_shutdown() {
    std::lock_guard<std::mutex> lock(g_audioMutex);
    if (g_voice) {
        AXSetVoiceState(g_voice, AX_VOICE_STATE_STOPPED);
        AXFreeVoice(g_voice);
        g_voice = nullptr;
    }
    if (g_ownsAx) {
        AXQuit();
        g_ownsAx = false;
    }
}

#else

bool wiiu_audio_init() { return false; }
void wiiu_audio_push(const int16_t*, int) {}
void wiiu_audio_shutdown() {}

#endif

// hle_audio.cpp uses the same host sink symbol as the desktop backends.
void platform_audio_push(const int16_t* samples, int frames) {
    wiiu_audio_push(samples, frames);
}
