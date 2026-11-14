#pragma once

#include <algorithm>
#include <cmath>

namespace mw {

// Analog-style ADSR (exponential segments). Re-triggering starts the attack from the current
// level, so retriggers and legato never click.
class Adsr {
public:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };

    void setSampleRate(float sr) { sampleRate_ = sr; }

    // Times in seconds, sustain 0..1. Cheap enough to call once per block.
    void set(float attack, float decay, float sustain, float release) {
        sustain_ = sustain;
        attackCoef_ = coef(attack * sampleRate_, kRatioA);
        attackBase_ = (1.f + kRatioA) * (1.f - attackCoef_);
        decayCoef_ = coef(decay * sampleRate_, kRatioDR);
        decayBase_ = (sustain_ - kRatioDR) * (1.f - decayCoef_);
        releaseCoef_ = coef(release * sampleRate_, kRatioDR);
        releaseBase_ = -kRatioDR * (1.f - releaseCoef_);
    }

    void gateOn() { stage_ = Stage::Attack; }
    void gateOff() {
        if (stage_ != Stage::Idle) stage_ = Stage::Release;
    }
    void reset() {
        stage_ = Stage::Idle;
        out_ = 0.f;
    }

    float next() {
        switch (stage_) {
            case Stage::Idle: break;
            case Stage::Attack:
                out_ = attackBase_ + out_ * attackCoef_;
                if (out_ >= 1.f) {
                    out_ = 1.f;
                    stage_ = Stage::Decay;
                }
                break;
            case Stage::Decay:
                out_ = decayBase_ + out_ * decayCoef_;
                if (out_ <= sustain_) {
                    out_ = sustain_;
                    stage_ = Stage::Sustain;
                }
                break;
            case Stage::Sustain:
                out_ += (sustain_ - out_) * 0.005f;  // follows sustain-knob changes smoothly
                break;
            case Stage::Release:
                out_ = releaseBase_ + out_ * releaseCoef_;
                if (out_ <= 0.f) {
                    out_ = 0.f;
                    stage_ = Stage::Idle;
                }
                break;
        }
        return out_;
    }

    Stage stage() const { return stage_; }
    bool isIdle() const { return stage_ == Stage::Idle; }
    float level() const { return out_; }

private:
    static float coef(float samples, float ratio) {
        samples = std::max(samples, 1.f);
        return std::exp(-std::log((1.f + ratio) / ratio) / samples);
    }

    static constexpr float kRatioA = 0.3f;
    static constexpr float kRatioDR = 0.0001f;

    float sampleRate_ = 48000.f;
    Stage stage_ = Stage::Idle;
    float out_ = 0.f;
    float sustain_ = 1.f;
    float attackCoef_ = 0.f, attackBase_ = 0.f;
    float decayCoef_ = 0.f, decayBase_ = 0.f;
    float releaseCoef_ = 0.f, releaseBase_ = 0.f;
};

}  // namespace mw
