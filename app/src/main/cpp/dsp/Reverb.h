#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace mw {

// 8-line feedback delay network reverb: input diffusion (4 allpasses), Hadamard mixing,
// per-line damping, decay set by RT60. Size and damping can be moved freely while playing.
class FdnReverb {
public:
    static constexpr int kLines = 8;

    // Allocates; call off the audio thread.
    void prepare(float sampleRate) {
        sampleRate_ = sampleRate;
        static constexpr float kLineMs[kLines] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.1f, 73.3f};
        static constexpr float kDiffMs[4] = {4.77f, 3.59f, 12.73f, 9.30f};
        for (int i = 0; i < kLines; ++i) {
            lines_[i].init(static_cast<int>(kLineMs[i] * 0.001f * sampleRate));
            lp_[i] = 0.f;
        }
        for (int i = 0; i < 4; ++i) diffusers_[i].init(static_cast<int>(kDiffMs[i] * 0.001f * sampleRate));
        lastSize_ = lastDamp_ = -1.f;
    }

    // Adds the reverb of (L+R)/2 into L/R. size/damp are read once per block, mix per sample.
    template <typename Param>
    void process(float* L, float* R, int n, float size, float damp, Param mix) {
        if (lines_[0].buf.empty()) return;
        updateCoefficients(size, damp);
        for (int i = 0; i < n; ++i) {
            float x = 0.5f * (L[i] + R[i]);
            for (auto& d : diffusers_) x = d.process(x, 0.6f);

            std::array<float, kLines> v;
            for (int k = 0; k < kLines; ++k) {
                const float out = lines_[k].read();
                lp_[k] += (out - lp_[k]) * dampCoef_;
                v[k] = lp_[k];
            }
            const float outL = v[0] - v[1] + v[2] - v[3] + v[4] - v[5] + v[6] - v[7];
            const float outR = v[0] + v[1] - v[2] - v[3] + v[4] + v[5] - v[6] - v[7];

            hadamard(v);
            for (int k = 0; k < kLines; ++k) lines_[k].write(x + v[k] * gain_[k]);

            const float m = mix(i);
            L[i] += outL * 0.25f * m;
            R[i] += outR * 0.25f * m;
        }
    }

    void clear() {
        for (auto& l : lines_) std::fill(l.buf.begin(), l.buf.end(), 0.f);
        for (auto& d : diffusers_) std::fill(d.buf.begin(), d.buf.end(), 0.f);
        lp_.fill(0.f);
    }

private:
    struct Line {
        std::vector<float> buf;
        int pos = 0;
        void init(int length) {
            buf.assign(std::max(length, 1), 0.f);
            pos = 0;
        }
        float read() const { return buf[pos]; }
        void write(float v) {
            buf[pos] = v;
            if (++pos >= static_cast<int>(buf.size())) pos = 0;
        }
    };

    struct Allpass {
        std::vector<float> buf;
        int pos = 0;
        void init(int length) {
            buf.assign(std::max(length, 1), 0.f);
            pos = 0;
        }
        float process(float x, float g) {
            const float d = buf[pos];
            const float w = x + g * d;
            buf[pos] = w;
            if (++pos >= static_cast<int>(buf.size())) pos = 0;
            return d - g * w;
        }
    };

    // Normalised 8x8 Hadamard transform (energy preserving).
    static void hadamard(std::array<float, kLines>& v) {
        for (int len = 1; len < kLines; len <<= 1) {
            for (int i = 0; i < kLines; i += len << 1) {
                for (int j = i; j < i + len; ++j) {
                    const float a = v[j], b = v[j + len];
                    v[j] = a + b;
                    v[j + len] = a - b;
                }
            }
        }
        const float s = 1.f / std::sqrt(static_cast<float>(kLines));
        for (float& x : v) x *= s;
    }

    void updateCoefficients(float size, float damp) {
        if (size == lastSize_ && damp == lastDamp_) return;
        lastSize_ = size;
        lastDamp_ = damp;
        const float rt60 = 0.3f * std::pow(30.f, size);  // 0.3 s .. 9 s
        for (int k = 0; k < kLines; ++k) {
            const float len = static_cast<float>(lines_[k].buf.size());
            gain_[k] = std::pow(10.f, -3.f * len / (rt60 * sampleRate_));
        }
        // Damping: one-pole lowpass in the loop from ~16 kHz (0) down to ~1.5 kHz (1).
        const float fc = 16000.f * std::pow(0.094f, damp);
        dampCoef_ = 1.f - std::exp(-2.f * static_cast<float>(M_PI) * fc / sampleRate_);
    }

    float sampleRate_ = 48000.f;
    std::array<Line, kLines> lines_;
    std::array<Allpass, 4> diffusers_;
    std::array<float, kLines> lp_{};
    std::array<float, kLines> gain_{};
    float dampCoef_ = 0.5f;
    float lastSize_ = -1.f, lastDamp_ = -1.f;
};

}  // namespace mw
