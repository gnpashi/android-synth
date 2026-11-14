#pragma once

#include <algorithm>
#include <cmath>

#include "Wavetable.h"

namespace mw {

// Band-limited wavetable oscillator with continuous frame morphing (position) and a short
// crossfade when the selected table changes, so switching tables while a note plays never clicks.
class WavetableOsc {
public:
    void setBank(const WavetableBank* bank) { bank_ = bank; }

    void setSampleRate(float sr) {
        sampleRate_ = sr;
        fadeStep_ = 1.f / (0.01f * sr);  // 10 ms table crossfade
        // Allow harmonics up to (sr - 18 kHz): anything above Nyquist folds back above 18 kHz.
        aliasLimit_ = std::max(0.5f, (sr - 18000.f) / sr);
    }

    void resetPhase(double phase = 0.0) { phase_ = phase; }

    void setTable(int index) {
        if (!bank_) return;
        index = std::clamp(index, 0, bank_->size() - 1);
        if (index == table_) return;
        prevTable_ = table_;
        table_ = index;
        fade_ = 1.f;
    }

    // Adds n samples to out. inc (cycles/sample), position (0..1) and gain are linearly ramped
    // across the block from *Start to *End.
    void render(float* out, int n, float incStart, float incEnd, float posStart, float posEnd,
                float gainStart, float gainEnd) {
        if (!bank_ || bank_->size() == 0) return;
        const float invN = 1.f / static_cast<float>(n);
        const float dInc = (incEnd - incStart) * invN;
        const float dPos = (posEnd - posStart) * invN;
        const float dGain = (gainEnd - gainStart) * invN;
        const int level = Wavetable::levelFor(std::max(incStart, incEnd), aliasLimit_);
        const Wavetable& cur = bank_->get(table_);
        const Wavetable* prev = fade_ > 0.f ? &bank_->get(prevTable_) : nullptr;

        float inc = incStart, pos = posStart, gain = gainStart;
        for (int i = 0; i < n; ++i) {
            float v = sample(cur, level, pos);
            if (prev) {
                v += (sample(*prev, level, pos) - v) * fade_;
                fade_ -= fadeStep_;
                if (fade_ <= 0.f) {
                    fade_ = 0.f;
                    prev = nullptr;
                }
            }
            out[i] += v * gain;
            phase_ += inc;
            if (phase_ >= 1.0) phase_ -= 1.0;
            inc += dInc;
            pos += dPos;
            gain += dGain;
        }
    }

private:
    float sample(const Wavetable& wt, int level, float pos) const {
        const float idx = static_cast<float>(phase_ * Wavetable::kSize);
        const int i0 = static_cast<int>(idx);
        const float fr = idx - static_cast<float>(i0);

        const int frames = wt.numFrames();
        const float fpos = std::clamp(pos, 0.f, 1.f) * static_cast<float>(frames - 1);
        const int f0 = std::min(static_cast<int>(fpos), frames - 1);
        const int f1 = std::min(f0 + 1, frames - 1);
        const float ff = fpos - static_cast<float>(f0);

        const float* a = wt.frame(level, f0);
        const float va = a[i0] + (a[i0 + 1] - a[i0]) * fr;
        if (f1 == f0 || ff <= 0.f) return va;
        const float* b = wt.frame(level, f1);
        const float vb = b[i0] + (b[i0 + 1] - b[i0]) * fr;
        return va + (vb - va) * ff;
    }

    const WavetableBank* bank_ = nullptr;
    float sampleRate_ = 48000.f;
    float aliasLimit_ = 0.5f;
    double phase_ = 0.0;
    int table_ = 0;
    int prevTable_ = 0;
    float fade_ = 0.f;
    float fadeStep_ = 1.f / 480.f;
};

}  // namespace mw
