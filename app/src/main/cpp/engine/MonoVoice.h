#pragma once

#include <algorithm>
#include <cmath>

#include "dsp/Smoother.h"
#include "dsp/WavetableOsc.h"
#include "params/ParamStore.h"

namespace mw {

// Stage 1 voice: one wavetable oscillator with a click-free gate envelope.
// Stage 2 replaces this with a polyphonic voice (filter + ADSRs).
class MonoVoice {
public:
    void setBank(const WavetableBank* bank) { osc_.setBank(bank); }

    void setSampleRate(float sr) {
        sampleRate_ = sr;
        osc_.setSampleRate(sr);
        attackStep_ = 1.f / (0.003f * sr);   // 3 ms
        releaseStep_ = 1.f / (0.040f * sr);  // 40 ms
    }

    // retrigger=false means legato: pitch changes, envelope keeps going.
    void noteOn(int note, int velocity, bool retrigger) {
        if (retrigger && env_ <= 0.f) osc_.resetPhase(0.0);
        note_ = note;
        const float v = static_cast<float>(velocity) / 127.f;
        velGain_.target = 0.15f + 0.85f * v * v;
        if (env_ <= 0.f) velGain_.snap(velGain_.target);
        gate_ = true;
    }

    void release() { gate_ = false; }
    void kill() {
        gate_ = false;
        env_ = 0.f;
    }

    bool isActive() const { return gate_ || env_ > 0.f; }
    int note() const { return note_; }

    // Adds n samples into out. bendSemis is the already-scaled pitch bend at block start/end.
    void render(float* out, int n, const ParamStore& p, float bendStart, float bendEnd,
                float modWheel) {
        if (!isActive()) return;

        osc_.setTable(p.stepped(ParamId::Osc1Table));
        const float octave = static_cast<float>(p.stepped(ParamId::Osc1Octave)) * 12.f;
        const float semisStart = static_cast<float>(note_) + octave + p.start(ParamId::Osc1Detune) * 0.01f + bendStart;
        const float semisEnd = static_cast<float>(note_) + octave + p.end(ParamId::Osc1Detune) * 0.01f + bendEnd;
        const float incStart = noteToHz(semisStart) / sampleRate_;
        const float incEnd = noteToHz(semisEnd) / sampleRate_;

        // Mod wheel temporarily sweeps wavetable position (stage 1 test routing).
        const float posStart = std::min(1.f, p.start(ParamId::Osc1Position) + modWheel);
        const float posEnd = std::min(1.f, p.end(ParamId::Osc1Position) + modWheel);

        velGain_.begin(n, 0.05f);

        // Envelope is linear per-sample, written into a scratch gain buffer.
        float envBuf[kMaxBlock];
        for (int i = 0; i < n; ++i) {
            if (gate_) {
                env_ = std::min(1.f, env_ + attackStep_);
            } else {
                env_ = std::max(0.f, env_ - releaseStep_);
            }
            envBuf[i] = env_ * velGain_.at(i) * p.at(ParamId::Osc1Level, i);
        }

        float oscBuf[kMaxBlock] = {};
        osc_.render(oscBuf, n, incStart, incEnd, posStart, posEnd, 1.f, 1.f);
        for (int i = 0; i < n; ++i) out[i] += oscBuf[i] * envBuf[i];
    }

    static constexpr int kMaxBlock = 64;

private:
    static float noteToHz(float semis) { return 440.f * std::exp2((semis - 69.f) / 12.f); }

    WavetableOsc osc_;
    BlockSmoother velGain_;
    float sampleRate_ = 48000.f;
    float env_ = 0.f;
    float attackStep_ = 0.f;
    float releaseStep_ = 0.f;
    bool gate_ = false;
    int note_ = 60;
};

}  // namespace mw
