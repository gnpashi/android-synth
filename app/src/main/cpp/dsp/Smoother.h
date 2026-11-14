#pragma once

#include <cmath>

namespace mw {

// One-pole smoother evaluated once per block, linearly interpolated inside the block.
// Gives per-sample continuity (no zipper noise) at a fraction of the cost of per-sample smoothing.
struct BlockSmoother {
    float target = 0.f;
    float current = 0.f;
    float start = 0.f;
    float inc = 0.f;

    void snap(float v) {
        target = current = start = v;
        inc = 0.f;
    }

    // coef = 1 - exp(-blockFrames / (tau * sampleRate))
    void begin(int frames, float coef) {
        start = current;
        current += (target - current) * coef;
        if (std::fabs(target - current) < 1e-6f) current = target;
        inc = (current - start) / static_cast<float>(frames);
    }

    float at(int i) const { return start + inc * static_cast<float>(i); }
    float end() const { return current; }
};

inline float blockCoef(int frames, float tauSeconds, float sampleRate) {
    return 1.f - std::exp(-static_cast<float>(frames) / (tauSeconds * sampleRate));
}

}  // namespace mw
