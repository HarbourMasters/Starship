#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>

// Two mechanical clicks sampled at 8 kHz and packed as signed 4-bit companded PCM.
// Each nibble spans four output frames in Starship's 32 kHz mixer.
namespace AquasShutter {
inline constexpr uint8_t sample[] = {
#include "AquasShutter.inc"
};
// Nonnegative values are queued gains. Only the mixer advances a queued sound to playing and then idle.
inline constexpr int Idle = -1;
inline constexpr int Playing = -2;
inline std::atomic<int> playback{Idle};

inline bool Ready() {
    return playback.load() == Idle;
}

inline void Play(int gain) {
    int idle = Idle;
    playback.compare_exchange_strong(idle, std::max(0, gain));
}

inline void Mix(int16_t* output, unsigned frames, int channels) {
    static unsigned cursor = sizeof(sample) * 8;
    static int gain = 0;
    int requestedGain = playback.load();
    if (requestedGain >= 0) {
        cursor = 0;
        gain = requestedGain;
        playback.store(Playing);
    }
    if (cursor == sizeof(sample) * 8) {
        return;
    }
    for (unsigned frame = 0; frame < frames && cursor < sizeof(sample) * 8; ++frame, ++cursor) {
        int nibble = (sample[cursor / 8] >> ((cursor & 4) ? 0 : 4)) & 15;
        int level = nibble & 7;
        int value = level * level * gain * ((nibble & 8) ? -1 : 1);
        for (int c = 0; c < channels; ++c) {
            auto& dest = output[frame * channels + c];
            dest = static_cast<int16_t>(std::clamp(static_cast<int>(dest) + value, -32768, 32767));
        }
    }
    if (cursor == sizeof(sample) * 8) {
        playback.store(Idle);
    }
}
}
