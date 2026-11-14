#pragma once

#include <algorithm>
#include <cmath>

#include "Params.h"
#include "dsp/Smoother.h"

namespace mw {

// Owned by the audio thread. Every parameter has a target set from events and a smoothed value
// that DSP code reads per sample via at(id, i).
class ParamStore {
public:
    ParamStore() {
        for (int i = 0; i < kParamCount; ++i) s_[i].snap(kParamInfo[i].def);
    }

    void setSampleRate(float sr) { sampleRate_ = sr; }

    void setTarget(int id, float v) {
        if (id < 0 || id >= kParamCount) return;
        const ParamInfo& info = kParamInfo[id];
        v = std::clamp(v, info.min, info.max);
        if (info.stepped) {
            s_[id].snap(std::round(v));
        } else {
            s_[id].target = v;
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
    static constexpr float kTauSeconds = 0.012f;
    float sampleRate_ = 48000.f;
    BlockSmoother s_[kParamCount];
};

}  // namespace mw
