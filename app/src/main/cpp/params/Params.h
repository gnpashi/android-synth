#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace mw {

enum class ParamId : int {
#define PARAM(e, key, name, mn, mx, def, stepped, curve, unit) e,
#include "ParamDefs.inc"
#undef PARAM
    Count
};

inline constexpr int kParamCount = static_cast<int>(ParamId::Count);

struct ParamInfo {
    const char* key;
    const char* name;
    float min;
    float max;
    float def;
    bool stepped;
    int curve;
    const char* unit;
};

inline constexpr ParamInfo kParamInfo[kParamCount] = {
#define PARAM(e, key, name, mn, mx, def, stepped, curve, unit) {key, name, mn, mx, def, stepped != 0, curve, unit},
#include "ParamDefs.inc"
#undef PARAM
};

// Knob-space (0..1) conversion. Morphing and macro offsets work in this space so exponential
// parameters (cutoff, times) move perceptually evenly. Must match ParamInfo.kt.
inline float toNormalized(const ParamInfo& p, float v) {
    if (p.max <= p.min) return 0.f;
    if (p.curve == 1) return std::log(std::clamp(v, p.min, p.max) / p.min) / std::log(p.max / p.min);
    return (v - p.min) / (p.max - p.min);
}

inline float fromNormalized(const ParamInfo& p, float n) {
    n = std::clamp(n, 0.f, 1.f);
    float v = p.curve == 1 ? p.min * std::pow(p.max / p.min, n) : p.min + n * (p.max - p.min);
    v = std::clamp(v, p.min, p.max);
    return p.stepped ? std::round(v) : v;
}

// Global parameters that snapshots/morphing leave alone.
inline bool isMorphable(int id) {
    return id != static_cast<int>(ParamId::MasterVolume) && id != static_cast<int>(ParamId::PitchBendRange);
}

}  // namespace mw
