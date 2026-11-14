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

    // Returns the next value in -1..1.
    float next(float rateHz, int shape) {
        float v = 0.f;
        switch (shape) {
            case Sine: v = std::sin(2.f * static_cast<float>(M_PI) * phase_); break;
            case Triangle: v = 1.f - 4.f * std::fabs(phase_ - 0.5f); break;
            case Saw: v = 2.f * phase_ - 1.f; break;
            case Square: v = phase_ < 0.5f ? 1.f : -1.f; break;
            default: v = hold_; break;
        }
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
