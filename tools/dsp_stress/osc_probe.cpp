// Probes WavetableOsc + the raw tables for non-finite values.
#include <cmath>
#include <cstdio>

#include "dsp/WavetableOsc.h"

using namespace mw;

int main() {
    WavetableBank bank;
    bank.build();
    // 1. Raw table data
    for (int t = 0; t < bank.size(); ++t) {
        const Wavetable& wt = bank.get(t);
        int bad = 0;
        float peak = 0;
        for (int l = 0; l < Wavetable::kLevels; ++l)
            for (int f = 0; f < wt.numFrames(); ++f)
                for (int i = 0; i <= Wavetable::kSize; ++i) {
                    const float v = wt.frame(l, f)[i];
                    if (!std::isfinite(v)) ++bad;
                    else peak = std::fmax(peak, std::fabs(v));
                }
        std::printf("table %d %-8s frames %2d  non-finite %d  peak %.3f\n", t, wt.name().c_str(), wt.numFrames(), bad,
                    peak);
    }
    // 2. Oscillator over notes / positions / tables
    for (int t = 0; t < bank.size(); ++t) {
        int bad = 0;
        for (int note = 0; note < 128; note += 3) {
            for (float pos = 0.f; pos <= 1.f; pos += 0.125f) {
                WavetableOsc osc;
                osc.setBank(&bank);
                osc.setSampleRate(48000.f);
                osc.setTable(t);
                const float inc = 440.f * std::exp2((note - 69.f) / 12.f) / 48000.f;
                float buf[64] = {};
                for (int b = 0; b < 20; ++b) {
                    for (float& x : buf) x = 0;
                    osc.render(buf, 64, inc, inc, pos, pos, 1.f, 1.f);
                    for (float x : buf)
                        if (!std::isfinite(x)) ++bad;
                }
                if (bad) {
                    std::printf("  NaN: table %d note %d pos %.3f\n", t, note, pos);
                    goto next;
                }
            }
        }
    next:
        std::printf("osc table %d: %s\n", t, bad ? "NON-FINITE" : "ok");
    }
    return 0;
}
