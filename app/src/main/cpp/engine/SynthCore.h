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

namespace mw {

// All sound generation, independent of Oboe / Android so it can be stress-tested natively.
// Everything except prepare() and the const getters runs on the audio thread.
class SynthCore {
public:
    static constexpr int kVoices = 8;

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

private:
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void setSustain(bool on);
    void allNotesOff();
    static bool allFinite(const float* x, int n);
    void reportNonFinite(int stage);

    WavetableBank bank_;
    ParamStore params_;
    Voice voices_[kVoices];
    Lfo lfo_;
    PingPongDelay delay_;
    FdnReverb reverb_;

    uint32_t ageCounter_ = 0;
    bool sustain_ = false;
    BlockSmoother bend_;      // -1..1
    BlockSmoother modWheel_;  // 0..1
    BlockSmoother pressure_;  // 0..1
    BlockSmoother modeWeight_[3];
    float sampleRate_ = 48000.f;

    std::atomic<int> activeNote_{-1};
    std::atomic<int> activeVoices_{0};
    std::atomic<int> nonFiniteCount_{0};
    std::atomic<int> nonFiniteStage_{0};
    std::atomic<int> lastParamId_{-1};
    std::atomic<int> ccSeen_[128] = {};
};

}  // namespace mw
