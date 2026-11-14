#include "SynthEngine.h"

#include <android/log.h>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "util/Denormals.h"

#define LOG_TAG "MorphwaveEngine"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace mw {

SynthEngine::SynthEngine() {
    const auto t0 = std::chrono::steady_clock::now();
    bank_.build();
    const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    LOGI("Built %d wavetables in %.1f ms", bank_.size(), ms);
    for (Voice& v : voices_) v.setBank(&bank_);
    bend_.snap(0.f);
    modWheel_.snap(0.f);
    pressure_.snap(0.f);
    modeWeight_[0].snap(1.f);
    modeWeight_[1].snap(0.f);
    modeWeight_[2].snap(0.f);
    prepare(48000.f);
}

SynthEngine::~SynthEngine() {
    midiReader_.close();
    stop();
}

bool SynthEngine::start() {
    std::lock_guard<std::mutex> lock(streamMutex_);
    wantRunning_.store(true);
    if (stream_) return true;
    return openStreamLocked();
}

void SynthEngine::stop() {
    std::lock_guard<std::mutex> lock(streamMutex_);
    wantRunning_.store(false);
    closeStreamLocked();
}

bool SynthEngine::openStreamLocked() {
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output)
        ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
        ->setSharingMode(oboe::SharingMode::Exclusive)
        ->setFormat(oboe::AudioFormat::Float)
        ->setFormatConversionAllowed(true)
        ->setChannelCount(oboe::ChannelCount::Stereo)
        ->setDataCallback(this)
        ->setErrorCallback(this);

    oboe::Result result = builder.openStream(stream_);
    if (result != oboe::Result::OK || !stream_) {
        LOGE("openStream failed: %s", oboe::convertToText(result));
        stream_.reset();
        return false;
    }

    prepare(static_cast<float>(stream_->getSampleRate()));
    // Start at the smallest safe buffer; the latency tuner grows it only if underruns happen.
    stream_->setBufferSizeInFrames(stream_->getFramesPerBurst() * 2);
    tuner_ = std::make_unique<oboe::LatencyTuner>(*stream_);

    LOGI("Stream: %s, %s, %d Hz, burst %d, buffer %d/%d, format %s",
         stream_->getAudioApi() == oboe::AudioApi::AAudio ? "AAudio" : "OpenSLES",
         stream_->getSharingMode() == oboe::SharingMode::Exclusive ? "exclusive" : "shared",
         stream_->getSampleRate(), stream_->getFramesPerBurst(), stream_->getBufferSizeInFrames(),
         stream_->getBufferCapacityInFrames(), oboe::convertToText(stream_->getFormat()));

    result = stream_->requestStart();
    if (result != oboe::Result::OK) {
        LOGE("requestStart failed: %s", oboe::convertToText(result));
        closeStreamLocked();
        return false;
    }
    return true;
}

void SynthEngine::closeStreamLocked() {
    if (stream_) {
        stream_->stop();
        stream_->close();
        stream_.reset();
    }
    tuner_.reset();
}

void SynthEngine::onErrorAfterClose(oboe::AudioStream*, oboe::Result error) {
    // Typically ErrorDisconnected: headphones / USB audio plugged or unplugged. Reopen on the new route.
    LOGW("Stream closed: %s", oboe::convertToText(error));
    std::lock_guard<std::mutex> lock(streamMutex_);
    stream_.reset();
    tuner_.reset();
    if (wantRunning_.load()) openStreamLocked();
}

void SynthEngine::prepare(float sampleRate) {
    // Only called while no stream is running.
    sampleRate_ = sampleRate;
    params_.setSampleRate(sampleRate);
    for (Voice& v : voices_) v.setSampleRate(sampleRate);
    lfo_.setSampleRate(sampleRate);
    delay_.prepare(sampleRate, 2.1f);
    reverb_.prepare(sampleRate);
}

EngineStats SynthEngine::stats() {
    EngineStats s;
    s.cpuLoad = cpuLoad_.load(std::memory_order_relaxed);
    s.midiEvents = static_cast<float>(midiReader_.eventCount());
    s.activeNote = static_cast<float>(activeNote_.load(std::memory_order_relaxed));
    s.activeVoices = static_cast<float>(activeVoices_.load(std::memory_order_relaxed));
    std::lock_guard<std::mutex> lock(streamMutex_);
    if (!stream_) return s;
    s.running = 1;
    s.sampleRate = static_cast<float>(stream_->getSampleRate());
    s.framesPerBurst = static_cast<float>(stream_->getFramesPerBurst());
    s.bufferSize = static_cast<float>(stream_->getBufferSizeInFrames());
    s.bufferCapacity = static_cast<float>(stream_->getBufferCapacityInFrames());
    s.exclusive = stream_->getSharingMode() == oboe::SharingMode::Exclusive ? 1.f : 0.f;
    s.aaudio = stream_->getAudioApi() == oboe::AudioApi::AAudio ? 1.f : 0.f;
    if (auto lat = stream_->calculateLatencyMillis(); lat) s.latencyMs = static_cast<float>(lat.value());
    if (auto x = stream_->getXRunCount(); x) s.xruns = static_cast<float>(x.value());
    return s;
}

// ---------------------------------------------------------------- audio thread

oboe::DataCallbackResult SynthEngine::onAudioReady(oboe::AudioStream* stream, void* audioData, int32_t numFrames) {
    const auto t0 = std::chrono::steady_clock::now();
    disableDenormals();
    if (tuner_) tuner_->tune();

    Event e;
    while (midiQueue_.pop(e)) handleEvent(e);
    while (uiQueue_.pop(e)) handleEvent(e);

    auto* out = static_cast<float*>(audioData);
    const int channels = stream->getChannelCount();
    float left[kMaxBlock];
    float right[kMaxBlock];
    int done = 0;
    while (done < numFrames) {
        const int n = std::min(kMaxBlock, numFrames - done);
        renderBlock(left, right, n);
        float* dst = out + static_cast<size_t>(done) * channels;
        if (channels >= 2) {
            for (int i = 0; i < n; ++i) {
                dst[i * channels] = left[i];
                dst[i * channels + 1] = right[i];
                for (int c = 2; c < channels; ++c) dst[i * channels + c] = 0.f;
            }
        } else {
            for (int i = 0; i < n; ++i) dst[i] = 0.5f * (left[i] + right[i]);
        }
        done += n;
    }

    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const double budget = static_cast<double>(numFrames) / sampleRate_;
    const float load = static_cast<float>(elapsed / budget);
    const float prev = cpuLoad_.load(std::memory_order_relaxed);
    cpuLoad_.store(prev + (load - prev) * 0.05f, std::memory_order_relaxed);
    return oboe::DataCallbackResult::Continue;
}

void SynthEngine::renderBlock(float* left, float* right, int n) {
    std::fill(left, left + n, 0.f);
    params_.beginBlock(n);
    const float coef = blockCoef(n, 0.008f, sampleRate_);
    bend_.begin(n, coef);
    modWheel_.begin(n, coef);
    pressure_.begin(n, coef);

    BlockContext ctx;

    // Filter mode is crossfaded (LP/BP/HP weights) so switching never clicks.
    const int mode = params_.stepped(ParamId::FilterMode);
    for (int m = 0; m < 3; ++m) {
        modeWeight_[m].target = m == mode ? 1.f : 0.f;
        modeWeight_[m].begin(n, coef);
        ctx.modeStart[m] = modeWeight_[m].start;
        ctx.modeInc[m] = modeWeight_[m].inc;
    }
    const float range = static_cast<float>(params_.stepped(ParamId::PitchBendRange));
    ctx.bendStart = bend_.start * range;
    ctx.bendEnd = bend_.end() * range;
    ctx.pressureStart = pressure_.start;
    ctx.pressureInc = pressure_.inc;

    // LFO (global). The mod wheel adds depth on top of the Depth knob.
    float lfoBuf[kMaxBlock];
    const int shape = params_.stepped(ParamId::LfoShape);
    for (int i = 0; i < n; ++i) {
        const float depth = std::min(1.f, params_.at(ParamId::LfoDepth, i) + modWheel_.at(i));
        lfoBuf[i] = lfo_.next(params_.at(ParamId::LfoRate, i), shape) * depth;
    }
    ctx.lfo = lfoBuf;
    ctx.lfoDepth = std::min(1.f, params_.end(ParamId::LfoDepth) + modWheel_.end());
    ctx.lfoDest = params_.stepped(ParamId::LfoDest);

    int active = 0;
    for (Voice& v : voices_) {
        if (!v.isActive()) continue;
        v.render(left, n, params_, ctx);
        ++active;
    }
    activeVoices_.store(active, std::memory_order_relaxed);

    // Voices are mono; effects make it stereo.
    for (int i = 0; i < n; ++i) {
        left[i] *= 0.5f;  // polyphony headroom
        right[i] = left[i];
    }

    const ParamStore& p = params_;
    delay_.process(left, right, n,
                   [&p](int i) { return p.at(ParamId::DelayTime, i); },
                   [&p](int i) { return p.at(ParamId::DelayFeedback, i); },
                   [&p](int i) { return p.at(ParamId::DelayMix, i); });
    reverb_.process(left, right, n, p.end(ParamId::ReverbSize), p.end(ParamId::ReverbDamp),
                    [&p](int i) { return p.at(ParamId::ReverbMix, i); });

    for (int i = 0; i < n; ++i) {
        const float v = params_.at(ParamId::MasterVolume, i);
        const float g = v * v;  // perceptual volume curve
        left[i] = std::tanh(left[i] * g);  // soft safety clip
        right[i] = std::tanh(right[i] * g);
    }
}

void SynthEngine::handleEvent(const Event& e) {
    switch (e.type) {
        case EventType::NoteOn: noteOn(e.data1, e.data2); break;
        case EventType::NoteOff: noteOff(e.data1); break;
        case EventType::PitchBend:
            bend_.target = std::clamp((static_cast<float>(e.value) - 8192.f) / 8192.f, -1.f, 1.f);
            break;
        case EventType::ChannelPressure: pressure_.target = e.data2 / 127.f; break;
        case EventType::ControlChange:
            switch (e.data1) {
                case 1: modWheel_.target = e.data2 / 127.f; break;
                case 64: setSustain(e.data2 >= 64); break;
                case 120:  // all sound off
                    allNotesOff();
                    for (Voice& v : voices_) v.kill();
                    break;
                case 123: allNotesOff(); break;
                default: break;
            }
            break;
        case EventType::SetParam: params_.setTarget(e.value, e.fvalue); break;
        case EventType::AllNotesOff: allNotesOff(); break;
    }
}

// ---------------------------------------------------------------- voice allocation

void SynthEngine::noteOn(int note, int velocity) {
    const uint32_t age = ++ageCounter_;
    activeNote_.store(note, std::memory_order_relaxed);

    // 1. Same key still sounding (released, sustained or stealing): retrigger that voice.
    for (Voice& v : voices_) {
        if (v.isActive() && v.note() == note) {
            v.start(note, velocity, age);
            return;
        }
    }
    // 2. A free voice.
    for (Voice& v : voices_) {
        if (!v.isActive()) {
            v.start(note, velocity, age);
            return;
        }
    }
    // 3. Steal: oldest releasing voice, else oldest sustained-only voice, else oldest held voice.
    Voice* victim = nullptr;
    auto pick = [&](auto pred) {
        for (Voice& v : voices_) {
            if (pred(v) && (!victim || v.age() < victim->age())) victim = &v;
        }
    };
    pick([](const Voice& v) { return v.isReleasing(); });
    if (!victim) pick([](const Voice& v) { return !v.held(); });
    if (!victim) pick([](const Voice&) { return true; });
    victim->steal(note, velocity, age);
}

void SynthEngine::noteOff(int note) {
    for (Voice& v : voices_) {
        if (v.isActive() && v.note() == note && v.held()) {
            if (sustain_) {
                v.setHeld(false);
                v.setSustained(true);
            } else {
                v.release();
            }
        }
    }
    if (activeNote_.load(std::memory_order_relaxed) == note) activeNote_.store(-1, std::memory_order_relaxed);
}

void SynthEngine::setSustain(bool on) {
    if (sustain_ && !on) {
        for (Voice& v : voices_) {
            if (v.sustained() && !v.held()) v.release();
        }
    }
    sustain_ = on;
}

void SynthEngine::allNotesOff() {
    sustain_ = false;
    for (Voice& v : voices_) {
        if (v.isActive()) v.release();
    }
    activeNote_.store(-1, std::memory_order_relaxed);
}

}  // namespace mw
