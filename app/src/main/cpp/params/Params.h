#pragma once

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

}  // namespace mw
