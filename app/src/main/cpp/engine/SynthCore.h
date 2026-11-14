#pragma once

#include <atomic>
#include <cstdint>

#include "Event.h"
#include "Voice.h"
#include "dsp/Delay.h"
#include "dsp/Lfo.h"
#include "dsp/Reverb.h"
#include "dsp/Smoother.h"
#include "dsp/Wavetable.h"
#include "params/ParamStore.h"
#include "util/SpscQueue.h"

namespace mw {

// All sound generation, independent of Oboe / Android so it can be stress-tested natively.
// Everything except prepare() and the const getters runs on the audio thread.
//
// Parameter flow:  base (knobs / morph pad)  + macro & hold offsets  + mod-matrix global sources
//                  -> global ParamStore (effects, LFO, master)
//                  + mod-matrix per-note sources (velocity, key) and per-note morph position
//                  -> each Voice's own parameter set.
class SynthCore {
public:
    static constexpr int kVoices = 8;
    static constexpr int kSnapshots = 4;     // morph pad corners: A=top-left, B=top-right, C=bottom-left, D=bottom-right
    static constexpr int kMacroSlots = 8;    // 0-3 macro knobs, 4-7 hold buttons
    static constexpr int kMacroAssigns = 8;  // parameters per slot
    static constexpr int kModRoutes = 8;     // mod matrix rows

    // Mod matrix sources. Velocity and Key are per note; the rest are global.
    enum ModSource : uint8_t { SrcVelocity = 0, SrcKey, SrcModWheel, SrcAftertouch, SrcLfo, SrcBend, kSourceCount };
    // Mod matrix destinations beyond the parameter ids.
    static constexpr int kDestMorphX = 1000;
    static constexpr int kDestMorphY = 1001;

    enum VoiceMode { Poly = 0, Mono = 1, Legato = 2 };

    SynthCore();

    // Allocates; call only while audio is not running.
    void prepare(float sampleRate);

    void handleEvent(const Event& e);

    // Renders up to kMaxBlock frames into left/right.
    void renderBlock(float* left, float* right, int n);

    const WavetableBank& bank() const { return bank_; }
    float sampleRate() const { return sampleRate_; }

    // Thread-safe diagnostics.
    int activeNote() const { return activeNote_.load(std::memory_order_relaxed); }
    int activeVoices() const { return activeVoices_.load(std::memory_order_relaxed); }
    int nonFiniteCount() const { return nonFiniteCount_.load(std::memory_order_relaxed); }
    int nonFiniteStage() const { return nonFiniteStage_.load(std::memory_order_relaxed); }
    int lastParamId() const { return lastParamId_.load(std::memory_order_relaxed); }
    int ccCount(int cc) const { return ccSeen_[cc & 0x7F].load(std::memory_order_relaxed); }

    // UI thread only: values changed by MIDI CC mappings, and MIDI-learn results.
    bool popUiUpdate(UiUpdate& u) { return uiUpdates_.pop(u); }

    // Effective (post-macro, smoothed) values for the visualisations, published every block.
    enum Viz {
        VizOsc1Table, VizOsc1Pos, VizOsc1Level, VizOsc1Oct,
        VizOsc2Table, VizOsc2Pos, VizOsc2Level, VizOsc2Oct,
        VizCutoff, VizReso, VizMode, VizDrive, VizCount
    };
    float viz(int i) const { return viz_[i].load(std::memory_order_relaxed); }

    // Test hook: current pitch of voice 0 (semitones).
    float voicePitchForTest(int v) const { return voices_[v].pitch(); }

private:
    struct MacroAssign {
        int param = -1;
        float amount = 0.f;  // normalized offset at full macro value, -1..1
    };
    struct MacroSlot {
        float value = 0.f;
        MacroAssign assigns[kMacroAssigns];
    };
    struct ModRoute {
        uint8_t source = 255;  // ModSource, 255 = unused
        int dest = -1;         // param id, kDestMorphX or kDestMorphY
        float amount = 0.f;    // -1..1 (normalized knob range, or pad width for morph)
    };
    struct CcMap {
        uint8_t type = kNoTarget;
        int id = 0;
    };

    // notes
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void polyNoteOn(int note, float velocity, uint32_t age, float glideFrom);
    void monoNoteOn(int note, float velocity, uint32_t age);
    void setSustain(bool on);
    void allNotesOff();
    float applyVelocityCurve(int velocity) const;
    bool glideOn() const { return params_.target(static_cast<int>(ParamId::GlideTime)) >= 0.002f; }

    // morph / macros / matrix
    void applyMorph(float x, float y);
    void recomputeMacroOffsets();
    void updateGlobalModulation(float lfoValue);
    void computeVoice(Voice& v, float* targets);
    int cornerStepped(int id, int corner, float extraOffset) const;
    void steppedWeights(ParamId pid, const float* cornerW, float extraOffset, float* out, int count) const;
    void oscLayers(ParamId table, ParamId octave, const float* cornerW, const float* extra,
                   VoiceShape::OscLayers& out) const;
    static void cornerWeights(float x, float y, float* w);

    // MIDI CC
    void handleControlChange(int cc, int value);
    void applyMappedCc(int cc, int value);

    // diagnostics
    static bool allFinite(const float* x, int n);
    void reportNonFinite(int stage);
    void publishViz();

    CcMap ccMap_[128];
    uint8_t learnType_ = kNoTarget;
    int learnId_ = 0;
    float morphX_ = 0.f, morphY_ = 0.f;
    SpscQueue<UiUpdate, 512> uiUpdates_;
    std::atomic<float> viz_[VizCount] = {};

    float morphW_[kSnapshots] = {1.f, 0.f, 0.f, 0.f};  // corner weights of the pad position
    bool fromMorph_[kParamCount] = {};                  // param follows the morph (not a knob edit)
    BlockSmoother lfoShapeW_[Lfo::kShapes];
    BlockSmoother lfoDestW_[4];

    float snapshots_[kSnapshots][kParamCount];
    float snapNorm_[kSnapshots][kParamCount];  // snapshots in knob space (cached for per-voice morph)
    MacroSlot macros_[kMacroSlots];
    float macroOffsets_[kParamCount] = {};
    float matrixOffsets_[kParamCount] = {};  // from global matrix sources
    float totalOffsets_[kParamCount] = {};   // macro + matrix (applied to the global ParamStore)
    float matrixMorphDx_ = 0.f, matrixMorphDy_ = 0.f;
    ModRoute routes_[kModRoutes];

    WavetableBank bank_;
    ParamStore params_;
    Voice voices_[kVoices];
    Lfo lfo_;
    PingPongDelay delay_;
    FdnReverb reverb_;

    uint32_t ageCounter_ = 0;
    bool sustain_ = false;
    int stack_[16] = {};  // held keys, mono/legato modes (last = most recent)
    int stackCount_ = 0;
    int lastMode_ = Poly;
    float lastPitch_ = NAN;  // pitch of the previous note, for glide
    float lastVelocity_ = 0.f, lastKey_ = 0.f;  // most recent note, for per-note sources on global params
    BlockSmoother bend_;      // -1..1
    BlockSmoother modWheel_;  // 0..1
    BlockSmoother pressure_;  // 0..1
    float sampleRate_ = 48000.f;

    std::atomic<int> activeNote_{-1};
    std::atomic<int> activeVoices_{0};
    std::atomic<int> nonFiniteCount_{0};
    std::atomic<int> nonFiniteStage_{0};
    std::atomic<int> lastParamId_{-1};
    std::atomic<int> ccSeen_[128] = {};
};

}  // namespace mw
