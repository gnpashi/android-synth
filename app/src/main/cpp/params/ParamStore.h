#pragma once

#include <algorithm>
#include <cmath>

#include "Params.h"
#include "dsp/Smoother.h"

namespace mw {

// Owned by the audio thread. Each parameter has:
//   base   - set by the UI knobs or by the morph pad
//   offset - sum of macro / hold contributions, in normalized (knob) space
//   target - fromNormalized(toNormalized(base) + offset), approached by a smoother
// DSP code reads the smoothed value per sample via at(id, i).
class ParamStore {
public:
    ParamStore() {
        for (int i = 0; i < kParamCount; ++i) {
            base_[i] = kParamInfo[i].def;
            offset_[i] = 0.f;
            s_[i].snap(kParamInfo[i].def);
        }
    }

    void setSampleRate(float sr) { sampleRate_ = sr; }

    void setBase(int id, float v) {
        if (id < 0 || id >= kParamCount) return;
        base_[id] = std::clamp(v, kParamInfo[id].min, kParamInfo[id].max);
        apply(id);
    }

    float base(int id) const { return base_[id]; }
    // Effective (base + offsets) value the smoother is heading to.
    float target(int id) const { return s_[id].target; }

    // Replaces all macro offsets at once (normalized units).
    void setOffsets(const float* offsets) {
        for (int i = 0; i < kParamCount; ++i) {
            if (offsets[i] != offset_[i]) {
                offset_[i] = offsets[i];
                apply(i);
            }
        }
    }

    void beginBlock(int frames) {
        const float coef = blockCoef(frames, kTauSeconds, sampleRate_);
        for (auto& s : s_) s.begin(frames, coef);
    }

    float at(ParamId id, int i) const { return s_[static_cast<int>(id)].at(i); }
    float start(ParamId id) const { return s_[static_cast<int>(id)].start; }
    float end(ParamId id) const { return s_[static_cast<int>(id)].end(); }
    int stepped(ParamId id) const { return static_cast<int>(s_[static_cast<int>(id)].current); }

private:
    void apply(int id) {
        const ParamInfo& info = kParamInfo[id];
        float v = base_[id];
        if (offset_[id] != 0.f) v = fromNormalized(info, toNormalized(info, v) + offset_[id]);
        if (info.stepped) {
            s_[id].snap(std::round(v));
        } else {
            s_[id].target = v;
        }
    }

    static constexpr float kTauSeconds = 0.012f;
    float sampleRate_ = 48000.f;
    float base_[kParamCount];
    float offset_[kParamCount];
    BlockSmoother s_[kParamCount];
};

}  // namespace mw
