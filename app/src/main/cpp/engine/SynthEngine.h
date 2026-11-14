#pragma once

#include <oboe/Oboe.h>

#include <atomic>
#include <memory>
#include <mutex>

#include "Event.h"
#include "SynthCore.h"
#include "midi/MidiReader.h"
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

// Owns the Oboe stream and the event queues; all DSP lives in SynthCore.
class SynthEngine : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
public:
    SynthEngine();
    ~SynthEngine() override;

    bool start();
    void stop();

    // UI thread only (single producer).
    void pushUiEvent(const Event& e) { uiQueue_.push(e); }

    MidiReader& midi() { return midiReader_; }
    const WavetableBank& bank() const { return core_.bank(); }
    SynthCore& core() { return core_; }  // UI thread: only the thread-safe getters / popUiUpdate
    EngineStats stats();

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* stream, void* audioData, int32_t numFrames) override;
    void onErrorAfterClose(oboe::AudioStream* stream, oboe::Result error) override;

private:
    bool openStreamLocked();
    void closeStreamLocked();
    void logDiagnostics();

    SynthCore core_;

    SpscQueue<Event, 1024> uiQueue_;
    MidiQueue midiQueue_;
    MidiReader midiReader_{midiQueue_};

    std::mutex streamMutex_;
    std::shared_ptr<oboe::AudioStream> stream_;
    std::unique_ptr<oboe::LatencyTuner> tuner_;
    std::atomic<bool> wantRunning_{false};

    std::atomic<float> cpuLoad_{0.f};

    // Last values logged (UI thread only).
    int loggedNonFinite_ = 0;
    int loggedCc_[128] = {};
};

}  // namespace mw
