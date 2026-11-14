#pragma once

#include <oboe/Oboe.h>

#include <atomic>
#include <memory>
#include <mutex>

#include "Event.h"
#include "Voice.h"
#include "dsp/Delay.h"
#include "dsp/Lfo.h"
#include "dsp/Reverb.h"
#include "dsp/Smoother.h"
#include "dsp/Wavetable.h"
#include "midi/MidiReader.h"
#include "params/ParamStore.h"
#include "util/SpscQueue.h"

namespace mw {

struct EngineStats {
    float sampleRate = 0;
    float framesPerBurst = 0;
    float bufferSize = 0;
    float bufferCapacity = 0;
    float exclusive = 0;     // 1 = exclusive (MMAP) stream
    float aaudio = 0;        // 1 = AAudio, 0 = OpenSL ES
    float latencyMs = -1;    // output latency estimate, -1 if unknown
    float xruns = 0;
    float cpuLoad = 0;       // fraction of the callback budget used (0..1+)
    float midiEvents = 0;
    float activeNote = -1;
    float running = 0;
    float activeVoices = 0;
};

class SynthEngine : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
public:
    SynthEngine();
    ~SynthEngine() override;

    bool start();
    void stop();

    // UI thread only (single producer).
    void pushUiEvent(const Event& e) { uiQueue_.push(e); }

    MidiReader& midi() { return midiReader_; }
    const WavetableBank& bank() const { return bank_; }
    EngineStats stats();

    // oboe callbacks
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* stream, void* audioData, int32_t numFrames) override;
    void onErrorAfterClose(oboe::AudioStream* stream, oboe::Result error) override;

private:
    bool openStreamLocked();
    void closeStreamLocked();
    void prepare(float sampleRate);
    void handleEvent(const Event& e);
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void setSustain(bool on);
    void allNotesOff();
    void renderBlock(float* left, float* right, int n);

    static constexpr int kVoices = 8;

    WavetableBank bank_;
    ParamStore params_;
    Voice voices_[kVoices];

    SpscQueue<Event, 1024> uiQueue_;
    MidiQueue midiQueue_;
    MidiReader midiReader_{midiQueue_};

    // Audio-thread state
    uint32_t ageCounter_ = 0;
    bool sustain_ = false;
    BlockSmoother bend_;      // -1..1
    BlockSmoother modWheel_;  // 0..1
    BlockSmoother modeWeight_[3];
    BlockSmoother pressure_;  // channel aftertouch 0..1
    Lfo lfo_;
    PingPongDelay delay_;
    FdnReverb reverb_;
    float sampleRate_ = 48000.f;
    std::atomic<int> activeVoices_{0};

    // Stream management (non-audio threads)
    std::mutex streamMutex_;
    std::shared_ptr<oboe::AudioStream> stream_;
    std::unique_ptr<oboe::LatencyTuner> tuner_;
    std::atomic<bool> wantRunning_{false};

    // Stats written by the audio thread
    std::atomic<float> cpuLoad_{0.f};
    std::atomic<int> activeNote_{-1};
};

}  // namespace mw
