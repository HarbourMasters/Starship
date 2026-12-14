#pragma once

#include "port/resource/type/audio/Sample.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <vector>

namespace AquasBacoonRadio {
constexpr const char* DeathSamplePath = "ast_audio/ast_audio_v1_sample_15C0";
constexpr int GrainCount = 6;
constexpr int GrainFrames = 1920;
using Grain = std::array<int16_t, GrainFrames>;
inline std::array<Grain, GrainCount * 2> grains;
inline std::atomic<unsigned> requested{0};
inline unsigned randomState = 0xadb65393;

inline std::vector<int16_t> Decode(const SF64::SampleData& sample) {
    if (sample.codec != 0 || !sample.book || !sample.book->book || sample.book->order != 2 || !sample.sampleAddr ||
        sample.size > 16384 || sample.size < 9) {
        return {};
    }
    std::vector<int16_t> pcm(2, 0);
    pcm.reserve(2 + sample.size / 9 * 16);
    // Decode the two eight-sample groups in each N64 ADPCM frame, as in the game mixer.
    for (size_t f = 0; f + 9 <= sample.size; f += 9) {
        const uint8_t* frame = sample.sampleAddr + f;
        unsigned predictor = frame[0] & 15;
        if (predictor >= static_cast<unsigned>(sample.book->numPredictors)) {
            return {};
        }
        int scale = 1 << (frame[0] >> 4);
        const int16_t* book = sample.book->book + 16 * predictor;
        for (int group = 0; group < 2; group++) {
            std::array<int, 8> input;
            for (int i = 0; i < 8; i++) {
                int nibble = (frame[1 + group * 4 + i / 2] >> (i % 2 ? 0 : 4)) & 15;
                input[i] = (nibble >= 8 ? nibble - 16 : nibble) * scale;
            }
            int prev1 = pcm.back();
            int prev2 = pcm[pcm.size() - 2];
            for (int i = 0; i < 8; i++) {
                int64_t value = static_cast<int64_t>(input[i]) * 2048 + book[i] * prev2 + book[8 + i] * prev1;
                for (int j = 0; j < i; j++) {
                    value += static_cast<int64_t>(book[7 + i - j]) * input[j];
                }
                pcm.push_back(static_cast<int16_t>(std::clamp<int64_t>(value >> 11, -32768, 32767)));
            }
        }
    }
    return pcm;
}

inline bool Load() {
    const auto* sample = static_cast<const SF64::SampleData*>(ResourceGetDataByName(DeathSamplePath));
    if (!sample) return false;
    const auto pcm = Decode(*sample);
    if (pcm.size() < 3500) return false;

    // The low body of the groan supplies long vowels. Short slices of its sharper onset form consonants.
    for (int j = 0; j < GrainCount * 2; j++) {
        bool vowel = j < GrainCount;
        int count = vowel ? GrainFrames : 800;
        int start = vowel ? 1600 + j * 380 : 390 + (j - GrainCount) * 225;
        float low = 0.0f;
        float filtered = 0.0f;
        for (int i = 0; i < count; i++) {
            float at = start + i * (vowel ? 0.60f : 0.89f);
            size_t position = static_cast<size_t>(at);
            if (position + 1 >= pcm.size()) break;
            float sampleValue = pcm[position] + (pcm[position + 1] - pcm[position]) * (at - position);
            low += 0.09f * (sampleValue - low);
            filtered += 0.41f * (sampleValue - low - filtered);
            float envelope = std::min({ 1.0f, i / 105.0f, (count - i) / 250.0f });
            grains[j][i] = static_cast<int16_t>(std::clamp(filtered * envelope * 1.3f, -14000.0f, 14000.0f));
        }
    }
    return true;
}

inline void Play(bool vowel, float volume) {
    static const bool loaded = Load();
    if (!loaded || volume <= 0.0f) return;
    randomState = randomState * 1664525 + 1013904223;
    unsigned index = (randomState >> 16) % GrainCount + (vowel ? 0 : GrainCount);
    unsigned gain = static_cast<unsigned>(std::clamp(volume, 0.0f, 1.0f) * 255.0f);
    requested.store((gain << 8) | (index + 1), std::memory_order_release);
}

inline void Mix(int16_t* output, unsigned frames, int channels) {
    static const Grain* active;
    static unsigned position = GrainFrames;
    static int gain;
    if (unsigned grain = requested.exchange(0, std::memory_order_acquire)) {
        active = &grains[(grain & 255) - 1];
        gain = grain >> 8;
        position = 0;
    }
    for (unsigned i = 0; i < frames && position < GrainFrames; i++, position++) {
        int value = (*active)[position] * gain / 255;
        for (int channel = 0; channel < std::min(2, channels); channel++) {
            auto& sample = output[i * channels + channel];
            sample = static_cast<int16_t>(std::clamp(sample + value, -32768, 32767));
        }
    }
}
}
