#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "dsp/Adsr.h"
#include "dsp/SvFilter.h"
#include "dsp/WavetableOsc.h"
#include "params/ParamStore.h"

namespace mw {

inline constexpr int kMaxBlock = 64;

// Values shared by all voices for one render block (computed once by the engine).
struct BlockContext {
    float bendStart = 0.f, bendEnd = 0.f;  // semitones
    float modWheel = 0.f;                  // 0..1
    float modeStart[3] = {1.f, 0.f, 0.f};  // LP/BP/HP mix weights
    float modeInc[3] = {0.f, 0.f, 0.f};
};

class Voice {
public:
    void setBank(const WavetableBank* bank) { osc_.setBank(bank); }

    void setSampleRate(float sr) {
        sampleRate_ = sr;
        osc_.setSampleRate(sr);
        ampEnv_.setSampleRate(sr);
        filterEnv_.setSampleRate(sr);
        stealStep_ = 1.f / (0.003f * sr);  // 3 ms fade when stolen
        maxCutoff_ = sr * 0.45f;
    }

    // Start (or retrigger) a note. A voice that is still sounding keeps its phase and envelope
    // level, so retriggering the same key never clicks.
    void start(int note, int velocity, uint32_t age) {
        if (stealing_) {  // still fading out the previous note: just update what comes next
            pendingNote_ = note;
            pendingVelocity_ = velocity;
            pendingReleased_ = false;
            note_ = note;
            age_ = age;
            held_ = true;
            sustained_ = false;
            return;
        }
        if (!isActive()) {
            osc_.resetPhase(0.0);
            filter_.reset();
            ampEnv_.reset();
            filterEnv_.reset();
        }
        note_ = note;
        velocity_ = static_cast<float>(velocity) / 127.f;
        age_ = age;
        held_ = true;
        sustained_ = false;
        ampEnv_.gateOn();
        filterEnv_.gateOn();
    }

    // Take over a sounding voice: fade it out quickly, then start the new note.
    void steal(int note, int velocity, uint32_t age) {
        pendingNote_ = note;
        pendingVelocity_ = velocity;
        age_ = age;
        note_ = note;  // so noteOff for the new note finds this voice
        held_ = true;
        sustained_ = false;
        stealing_ = true;
    }

    void release() {
        held_ = false;
        sustained_ = false;
        if (stealing_) {
            pendingReleased_ = true;
            return;
        }
        ampEnv_.gateOff();
        filterEnv_.gateOff();
    }

    void kill() {
        ampEnv_.reset();
        filterEnv_.reset();
        stealing_ = false;
        held_ = sustained_ = false;
    }

    bool isActive() const { return stealing_ || !ampEnv_.isIdle(); }
    bool isReleasing() const { return !stealing_ && ampEnv_.stage() == Adsr::Stage::Release; }
    int note() const { return note_; }
    uint32_t age() const { return age_; }
    bool held() const { return held_; }
    void setHeld(bool h) { held_ = h; }
    bool sustained() const { return sustained_; }
    void setSustained(bool s) { sustained_ = s; }

    void render(float* out, int n, const ParamStore& p, const BlockContext& ctx) {
        if (!isActive()) return;

        // Envelope settings are taken once per block (they are smoothed in the ParamStore).
        ampEnv_.set(p.end(ParamId::AmpAttack), p.end(ParamId::AmpDecay), p.end(ParamId::AmpSustain),
                    p.end(ParamId::AmpRelease));
        filterEnv_.set(p.end(ParamId::FEnvAttack), p.end(ParamId::FEnvDecay), p.end(ParamId::FEnvSustain),
                       p.end(ParamId::FEnvRelease));

        // ---- oscillator
        osc_.setTable(p.stepped(ParamId::Osc1Table));
        const float octave = static_cast<float>(p.stepped(ParamId::Osc1Octave)) * 12.f;
        const float base = static_cast<float>(note_) + octave;
        const float incStart = hz(base + p.start(ParamId::Osc1Detune) * 0.01f + ctx.bendStart) / sampleRate_;
        const float incEnd = hz(base + p.end(ParamId::Osc1Detune) * 0.01f + ctx.bendEnd) / sampleRate_;
        const float posStart = std::min(1.f, p.start(ParamId::Osc1Position) + ctx.modWheel);
        const float posEnd = std::min(1.f, p.end(ParamId::Osc1Position) + ctx.modWheel);

        float buf[kMaxBlock] = {};
        osc_.render(buf, n, incStart, incEnd, posStart, posEnd, p.start(ParamId::Osc1Level),
                    p.end(ParamId::Osc1Level));

        // ---- per-voice constants for this block
        const float keyOct = (static_cast<float>(note_) - 60.f) / 12.f;
        const float velAmp = 1.f - p.end(ParamId::AmpVelocity) * (1.f - velocity_ * velocity_);
        const float cutStart = std::log2(p.start(ParamId::FilterCutoff));
        const float cutEnd = std::log2(p.end(ParamId::FilterCutoff));
        const float cutInc = (cutEnd - cutStart) / static_cast<float>(n);
        const float piOverSr = static_cast<float>(M_PI) / sampleRate_;

        for (int i = 0; i < n; ++i) {
            const float fe = filterEnv_.next();
            const float ae = ampEnv_.next();

            // Cutoff in octaves: base + envelope (±6 oct) + key tracking + velocity (up to +3 oct)
            const float oct = cutStart + cutInc * static_cast<float>(i) +
                              p.at(ParamId::FilterEnvAmount, i) * fe * 6.f +
                              p.at(ParamId::FilterKeyTrack, i) * keyOct +
                              p.at(ParamId::FilterVelocity, i) * (velocity_ - 0.5f) * 3.f;
            const float fc = std::clamp(std::exp2(oct), 16.f, maxCutoff_);
            const float g = std::tan(fc * piOverSr);
            const float res = p.at(ParamId::FilterResonance, i);
            const float k = 2.f - 1.97f * res;

            const float drive = p.at(ParamId::FilterDrive, i);
            const float x = std::tanh(buf[i] * (1.f + drive * 7.f)) / (1.f + drive * 1.5f);
            const SvFilter::Out f = filter_.process(x, g, k);

            const float fi = static_cast<float>(i);
            const float y = f.lp * (ctx.modeStart[0] + ctx.modeInc[0] * fi) +
                            f.bp * (ctx.modeStart[1] + ctx.modeInc[1] * fi) +
                            f.hp * (ctx.modeStart[2] + ctx.modeInc[2] * fi);

            float gain = ae * velAmp;
            if (stealing_) {
                stealGain_ -= stealStep_;
                if (stealGain_ <= 0.f) finishSteal();
                gain *= std::max(stealGain_, 0.f);
            }
            out[i] += y * gain;
        }
        if (stealing_ && stealGain_ <= 0.f) finishSteal();
    }

private:
    static float hz(float semis) { return 440.f * std::exp2((semis - 69.f) / 12.f); }

    void finishSteal() {
        if (!stealing_) return;
        stealing_ = false;
        stealGain_ = 1.f;
        ampEnv_.reset();
        filterEnv_.reset();
        const bool releasedMeanwhile = pendingReleased_;
        pendingReleased_ = false;
        start(pendingNote_, pendingVelocity_, age_);
        if (releasedMeanwhile) release();
    }

    WavetableOsc osc_;
    SvFilter filter_;
    Adsr ampEnv_;
    Adsr filterEnv_;

    float sampleRate_ = 48000.f;
    float maxCutoff_ = 20000.f;
    float stealStep_ = 1.f / 144.f;
    float stealGain_ = 1.f;

    int note_ = 60;
    float velocity_ = 0.8f;
    uint32_t age_ = 0;
    bool held_ = false;
    bool sustained_ = false;

    bool stealing_ = false;
    bool pendingReleased_ = false;
    int pendingNote_ = 60;
    int pendingVelocity_ = 100;
};

}  // namespace mw
