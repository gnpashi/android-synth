#pragma once

#include <cmath>

namespace mw {

// Zero-delay-feedback state-variable filter (Cytomic / Simper topology).
// Stable under per-sample cutoff modulation; produces LP, BP and HP simultaneously so the mode
// can be crossfaded without clicks.
class SvFilter {
public:
    struct Out {
        float lp, bp, hp;
    };

    void reset() { ic1_ = ic2_ = 0.f; }

    // g = tan(pi * fc / sr), k = 1/Q (2 = no resonance, ->0 = self-oscillation)
    Out process(float x, float g, float k) {
        const float a1 = 1.f / (1.f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = x - ic2_;
        const float v1 = a1 * ic1_ + a2 * v3;
        const float v2 = ic2_ + a2 * ic1_ + a3 * v3;
        ic1_ = 2.f * v1 - ic1_;
        ic2_ = 2.f * v2 - ic2_;
        return {v2, v1 * k, x - k * v1 - v2};  // BP scaled to unity peak gain
    }

private:
    float ic1_ = 0.f;
    float ic2_ = 0.f;
};

}  // namespace mw
