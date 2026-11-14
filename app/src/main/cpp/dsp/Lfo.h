#pragma once

#include <cmath>
#include <cstdint>

namespace mw {

// Global free-running LFO. Output is lightly smoothed (~1.5 ms) so square and sample-and-hold
// steps never click when routed to amplitude or cutoff.
class Lfo {
public:
    enum Shape { Sine = 0, Triangle, Saw, Square, SampleHold };

    void setSampleRate(float sr) {
        sampleRate_ = sr;
        smoothCoef_ = 1.f - std::exp(-1.f / (0.0015f * sr));
    }

    static constexpr int kShapes = 5;

    // Returns the next value in -1..1 as a weighted mix of the shapes (weights sum to 1), so the
    // shape itself can morph.
    float next(float rateHz, const float* shapeWeights) {
        const float* w = shapeWeights;
        float v = 0.f;
        if (w[Sine] > 0.f) v += w[Sine] * std::sin(2.f * static_cast<float>(M_PI) * phase_);
        if (w[Triangle] > 0.f) v += w[Triangle] * (1.f - 4.f * std::fabs(phase_ - 0.5f));
        if (w[Saw] > 0.f) v += w[Saw] * (2.f * phase_ - 1.f);
        if (w[Square] > 0.f) v += w[Square] * (phase_ < 0.5f ? 1.f : -1.f);
        if (w[SampleHold] > 0.f) v += w[SampleHold] * hold_;
        phase_ += rateHz / sampleRate_;
        if (phase_ >= 1.f) {
            phase_ -= 1.f;
            hold_ = random();
        }
        out_ += (v - out_) * smoothCoef_;
        return out_;
    }

private:
    float random() {
        seed_ = seed_ * 1664525u + 1013904223u;
        return static_cast<float>(seed_ >> 8) / static_cast<float>(1u << 23) - 1.f;
    }

    float sampleRate_ = 48000.f;
    float smoothCoef_ = 0.01f;
    float phase_ = 0.f;
    float hold_ = 0.f;
    float out_ = 0.f;
    uint32_t seed_ = 0x12345678u;
};

}  // namespace mw
