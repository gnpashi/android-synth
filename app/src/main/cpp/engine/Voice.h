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

    // LFO: per-sample value already scaled by depth (-depth..+depth), and how much of it goes to
    // each destination (weights, so the destination can morph too).
    enum LfoDest { Pitch = 0, Position = 1, Cutoff = 2, Amp = 3 };
    const float* lfo = nullptr;
    float lfoDepth = 0.f;
    float lfoDestW[4] = {1.f, 0.f, 0.f, 0.f};
};

// Per-voice stepped-parameter state, filled by the engine each block from the voice's own morph
// position. Each oscillator is rendered as up to 4 layers, one per morph corner (its own table
// and octave), crossfaded by the corner weights, so stepped parameters morph smoothly.
struct VoiceShape {
    struct OscLayers {
        int table[4] = {0, 0, 0, 0};
        int octave[4] = {0, 0, 0, 0};
        float weight[4] = {1.f, 0.f, 0.f, 0.f};
    };
    OscLayers osc[2];
    float filterMode[3] = {1.f, 0.f, 0.f};  // LP/BP/HP weights
};

class Voice {
public:
    void setBank(const WavetableBank* bank) {
        for (auto& slot : osc_)
            for (auto& o : slot) o.setBank(bank);
    }

    void setSampleRate(float sr) {
        sampleRate_ = sr;
        for (auto& slot : osc_)
            for (auto& o : slot) o.setSampleRate(sr);
        ampEnv_.setSampleRate(sr);
        filterEnv_.setSampleRate(sr);
        stealStep_ = 1.f / (0.003f * sr);  // 3 ms fade when stolen
        maxCutoff_ = sr * 0.45f;
        smoothCoef_ = blockCoef(kMaxBlock, 0.012f, sr);
        layerCoef_ = blockCoef(kMaxBlock, 0.01f, sr);
    }

    // Start (or retrigger) a note. velocity is 0..1 (after the velocity curve).
    // glideFrom: pitch (semitones) to glide from, or NaN for none.
    // A voice that is still sounding keeps its phase and envelope level, so retriggers never click.
    void start(int note, float velocity, uint32_t age, float glideFrom = NAN) {
        if (stealing_) {  // still fading out the previous note: just update what comes next
            pendingNote_ = note;
            pendingVelocity_ = velocity;
            pendingGlide_ = glideFrom;
            pendingReleased_ = false;
            note_ = note;
            age_ = age;
            held_ = true;
            sustained_ = false;
            return;
        }
        if (!isActive()) {
            // All layers start in phase, so crossfading between them is a clean timbre morph.
            for (auto& slot : osc_)
                for (auto& o : slot) o.resetPhase(0.0);
            snapState_ = true;
            filter_.reset();
            ampEnv_.reset();
            filterEnv_.reset();
        }
        note_ = note;
        velocity_ = velocity;
        age_ = age;
        held_ = true;
        sustained_ = false;
        pitchTarget_ = static_cast<float>(note);
        if (!std::isnan(glideFrom)) {
            pitch_ = glideFrom;
        } else if (snapState_) {
            pitch_ = pitchTarget_;
        }
        ampEnv_.gateOn();
        filterEnv_.gateOn();
    }

    // Legato: change pitch (gliding if glide is on) without retriggering the envelopes.
    void legatoTo(int note, float velocity) {
        if (stealing_ || !isActive()) {
            start(note, velocity, age_);
            return;
        }
        note_ = note;
        velocity_ = velocity;
        pitchTarget_ = static_cast<float>(note);
        held_ = true;
        sustained_ = false;
    }

    // Take over a sounding voice: fade it out quickly, then start the new note.
    void steal(int note, float velocity, uint32_t age, float glideFrom = NAN) {
        pendingNote_ = note;
        pendingVelocity_ = velocity;
        pendingGlide_ = glideFrom;
        age_ = age;
        note_ = note;  // so noteOff for the new note finds this voice
        velocity_ = velocity;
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
    float velocity() const { return velocity_; }
    float pitch() const { return pitch_; }
    uint32_t age() const { return age_; }
    bool held() const { return held_; }
    void setHeld(bool h) { held_ = h; }
    bool sustained() const { return sustained_; }
    void setSustained(bool s) { sustained_ = s; }

    // Per-voice parameter targets (global value + this note's modulation), set by the engine
    // before render(). A freshly started voice jumps straight to them; afterwards they glide.
    void setParamTargets(const float* targets) {
        for (int i = 0; i < kParamCount; ++i) {
            if (kParamInfo[i].stepped || snapState_) {
                vp_[i].snap(targets[i]);
            } else {
                vp_[i].target = targets[i];
            }
        }
    }

    VoiceShape& shape() { return shape_; }

    void render(float* out, int n, const BlockContext& ctx) {
        if (!isActive()) return;

        for (auto& s : vp_) s.begin(n, smoothCoef_);
        for (int m = 0; m < 3; ++m) {
            modeW_[m].target = shape_.filterMode[m];
            if (snapState_) modeW_[m].snap(shape_.filterMode[m]);
            modeW_[m].begin(n, smoothCoef_);
        }
        for (int s = 0; s < 2; ++s) {
            for (int c = 0; c < 4; ++c) {
                layerW_[s][c].target = shape_.osc[s].weight[c];
                if (snapState_) layerW_[s][c].snap(shape_.osc[s].weight[c]);
                layerW_[s][c].begin(n, layerCoef_);
            }
        }
        snapState_ = false;

        // Envelope settings are taken once per block (they are smoothed).
        ampEnv_.set(P(ParamId::AmpAttack).end(), P(ParamId::AmpDecay).end(), P(ParamId::AmpSustain).end(),
                    P(ParamId::AmpRelease).end());
        filterEnv_.set(P(ParamId::FEnvAttack).end(), P(ParamId::FEnvDecay).end(), P(ParamId::FEnvSustain).end(),
                       P(ParamId::FEnvRelease).end());

        // ---- glide (exponential, ~98% of the way after the glide time)
        const float pitchStart = pitch_;
        const float glide = P(ParamId::GlideTime).end();
        if (glide < 0.002f) {
            pitch_ = pitchTarget_;
        } else {
            pitch_ += (pitchTarget_ - pitch_) * blockCoef(n, glide * 0.25f, sampleRate_);
        }
        const float pitchEnd = pitch_;

        // ---- LFO routing (pitch / position use the block's first and last LFO values)
        const float lfoA = ctx.lfo ? ctx.lfo[0] : 0.f;
        const float lfoB = ctx.lfo ? ctx.lfo[n - 1] : 0.f;
        const float wPitch = ctx.lfoDestW[BlockContext::Pitch];
        const float wPos = ctx.lfoDestW[BlockContext::Position];
        const float wCut = ctx.lfo ? ctx.lfoDestW[BlockContext::Cutoff] : 0.f;
        const float wAmp = ctx.lfo ? ctx.lfoDestW[BlockContext::Amp] : 0.f;
        const float pitchA = pitchStart + ctx.bendStart + lfoA * 2.f * wPitch;  // vibrato ±2 semitones
        const float pitchB = pitchEnd + ctx.bendEnd + lfoB * 2.f * wPitch;
        const float posModA = lfoA * 0.5f * wPos;
        const float posModB = lfoB * 0.5f * wPos;

        // ---- oscillators (each as up to 4 crossfaded corner layers)
        float buf[kMaxBlock] = {};
        renderOsc(0, buf, n, ParamId::Osc1Detune, ParamId::Osc1Position, ParamId::Osc1Level, pitchA, pitchB,
                  posModA, posModB);
        renderOsc(1, buf, n, ParamId::Osc2Detune, ParamId::Osc2Position, ParamId::Osc2Level, pitchA, pitchB,
                  posModA, posModB);

        // ---- per-voice constants for this block
        const float keyOct = (pitchEnd - 60.f) / 12.f;
        const float velAmp = 1.f - P(ParamId::AmpVelocity).end() * (1.f - velocity_ * velocity_);
        const float cutStart = std::log2(P(ParamId::FilterCutoff).start);
        const float cutEnd = std::log2(P(ParamId::FilterCutoff).end());
        const float cutInc = (cutEnd - cutStart) / static_cast<float>(n);
        const float piOverSr = static_cast<float>(M_PI) / sampleRate_;
        const BlockSmoother& envAmt = P(ParamId::FilterEnvAmount);
        const BlockSmoother& keyTrack = P(ParamId::FilterKeyTrack);
        const BlockSmoother& filtVel = P(ParamId::FilterVelocity);
        const BlockSmoother& reso = P(ParamId::FilterResonance);
        const BlockSmoother& drive = P(ParamId::FilterDrive);

        for (int i = 0; i < n; ++i) {
            const float fe = filterEnv_.next();
            const float ae = ampEnv_.next();

            // Cutoff in octaves: base + envelope (±6 oct) + key tracking + velocity (up to +3 oct)
            const float fi = static_cast<float>(i);
            float oct = cutStart + cutInc * fi + envAmt.at(i) * fe * 6.f + keyTrack.at(i) * keyOct +
                        filtVel.at(i) * (velocity_ - 0.5f) * 3.f;
            if (wCut > 0.f) oct += ctx.lfo[i] * 4.f * wCut;  // ±4 octaves at full depth
            const float fc = std::clamp(std::exp2(oct), 16.f, maxCutoff_);
            const float g = std::tan(fc * piOverSr);
            const float k = 2.f - 1.97f * reso.at(i);

            const float d = drive.at(i);
            const float x = std::tanh(buf[i] * (1.f + d * 7.f)) / (1.f + d * 1.5f);
            const SvFilter::Out f = filter_.process(x, g, k);

            const float y = f.lp * modeW_[0].at(i) + f.bp * modeW_[1].at(i) + f.hp * modeW_[2].at(i);

            float gain = ae * velAmp;
            if (wAmp > 0.f) gain *= 1.f - wAmp * (0.5f * ctx.lfoDepth - 0.5f * ctx.lfo[i]);  // tremolo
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

    const BlockSmoother& P(ParamId id) const { return vp_[static_cast<int>(id)]; }

    void renderOsc(int slot, float* buf, int n, ParamId detune, ParamId position, ParamId level, float pitchA,
                   float pitchB, float posModA, float posModB) {
        const VoiceShape::OscLayers& layers = shape_.osc[slot];
        for (int c = 0; c < 4; ++c) osc_[slot][c].setTable(layers.table[c]);  // keep state current
        const float levelA = P(level).start, levelB = P(level).end();
        if (levelA <= 0.f && levelB <= 0.f) return;
        const float posA = std::clamp(P(position).start + posModA, 0.f, 1.f);
        const float posB = std::clamp(P(position).end() + posModB, 0.f, 1.f);
        for (int c = 0; c < 4; ++c) {
            const BlockSmoother& w = layerW_[slot][c];
            if (w.start < 1e-4f && w.end() < 1e-4f) continue;  // silent layer: skip
            const float oct = static_cast<float>(layers.octave[c]) * 12.f;
            const float incA = hz(pitchA + oct + P(detune).start * 0.01f) / sampleRate_;
            const float incB = hz(pitchB + oct + P(detune).end() * 0.01f) / sampleRate_;
            osc_[slot][c].render(buf, n, incA, incB, posA, posB, levelA * w.start, levelB * w.end());
        }
    }

    void finishSteal() {
        if (!stealing_) return;
        stealing_ = false;
        stealGain_ = 1.f;
        ampEnv_.reset();
        filterEnv_.reset();
        const bool releasedMeanwhile = pendingReleased_;
        pendingReleased_ = false;
        start(pendingNote_, pendingVelocity_, age_, pendingGlide_);
        if (releasedMeanwhile) release();
    }

    WavetableOsc osc_[2][4];      // [oscillator][corner layer]
    BlockSmoother layerW_[2][4];  // smoothed layer weights (~10 ms)
    BlockSmoother modeW_[3];
    BlockSmoother vp_[kParamCount];  // this voice's own smoothed parameters
    VoiceShape shape_;
    SvFilter filter_;
    Adsr ampEnv_;
    Adsr filterEnv_;

    float sampleRate_ = 48000.f;
    float maxCutoff_ = 20000.f;
    float smoothCoef_ = 0.1f;
    float layerCoef_ = 0.1f;
    float stealStep_ = 1.f / 144.f;
    float stealGain_ = 1.f;
    bool snapState_ = true;

    int note_ = 60;
    float pitch_ = 60.f;        // current (gliding) pitch in semitones
    float pitchTarget_ = 60.f;
    float velocity_ = 0.8f;
    uint32_t age_ = 0;
    bool held_ = false;
    bool sustained_ = false;

    bool stealing_ = false;
    bool pendingReleased_ = false;
    int pendingNote_ = 60;
    float pendingVelocity_ = 0.8f;
    float pendingGlide_ = NAN;
};

}  // namespace mw
