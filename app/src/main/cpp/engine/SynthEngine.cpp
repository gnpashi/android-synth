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
    voice_.setBank(&bank_);
    bend_.snap(0.f);
    modWheel_.snap(0.f);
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
    voice_.setSampleRate(sampleRate);
}

EngineStats SynthEngine::stats() {
    EngineStats s;
    s.cpuLoad = cpuLoad_.load(std::memory_order_relaxed);
    s.midiEvents = static_cast<float>(midiReader_.eventCount());
    s.activeNote = static_cast<float>(activeNote_.load(std::memory_order_relaxed));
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
    float mono[MonoVoice::kMaxBlock];
    int done = 0;
    while (done < numFrames) {
        const int n = std::min(MonoVoice::kMaxBlock, numFrames - done);
        renderBlock(mono, n);
        float* dst = out + static_cast<size_t>(done) * channels;
        for (int i = 0; i < n; ++i) {
            for (int c = 0; c < channels; ++c) dst[i * channels + c] = mono[i];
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

void SynthEngine::renderBlock(float* mono, int n) {
    std::fill(mono, mono + n, 0.f);
    params_.beginBlock(n);
    const float coef = blockCoef(n, 0.008f, sampleRate_);
    bend_.begin(n, coef);
    modWheel_.begin(n, coef);

    const float range = static_cast<float>(params_.stepped(ParamId::PitchBendRange));
    voice_.render(mono, n, params_, bend_.start * range, bend_.end() * range, modWheel_.end());

    for (int i = 0; i < n; ++i) {
        const float v = params_.at(ParamId::MasterVolume, i);
        const float x = mono[i] * v * v;  // perceptual volume curve
        mono[i] = std::tanh(x);           // soft safety clip
    }
}

void SynthEngine::handleEvent(const Event& e) {
    switch (e.type) {
        case EventType::NoteOn: noteOn(e.data1, e.data2); break;
        case EventType::NoteOff: noteOff(e.data1); break;
        case EventType::PitchBend:
            bend_.target = std::clamp((static_cast<float>(e.value) - 8192.f) / 8192.f, -1.f, 1.f);
            break;
        case EventType::ChannelPressure: pressure_ = e.data2 / 127.f; break;
        case EventType::ControlChange:
            switch (e.data1) {
                case 1: modWheel_.target = e.data2 / 127.f; break;
                case 64: {
                    const bool on = e.data2 >= 64;
                    if (sustain_ && !on && heldCount_ == 0) voice_.release();
                    sustain_ = on;
                    break;
                }
                case 120:  // all sound off
                    allNotesOff();
                    voice_.kill();
                    break;
                case 123: allNotesOff(); break;
                default: break;
            }
            break;
        case EventType::SetParam: params_.setTarget(e.value, e.fvalue); break;
        case EventType::AllNotesOff: allNotesOff(); break;
    }
}

void SynthEngine::noteOn(int note, int velocity) {
    // Remove if already held, then push to top (last-note priority).
    for (int i = 0; i < heldCount_; ++i) {
        if (held_[i] == note) {
            std::copy(held_ + i + 1, held_ + heldCount_, held_ + i);
            --heldCount_;
            break;
        }
    }
    if (heldCount_ == kMaxHeld) {
        std::copy(held_ + 1, held_ + heldCount_, held_);
        --heldCount_;
    }
    const bool wasHeld = heldCount_ > 0;
    held_[heldCount_++] = note;
    voice_.noteOn(note, velocity, !wasHeld);
    activeNote_.store(note, std::memory_order_relaxed);
}

void SynthEngine::noteOff(int note) {
    for (int i = 0; i < heldCount_; ++i) {
        if (held_[i] == note) {
            std::copy(held_ + i + 1, held_ + heldCount_, held_ + i);
            --heldCount_;
            break;
        }
    }
    if (heldCount_ > 0) {
        const int top = held_[heldCount_ - 1];
        if (top != voice_.note()) voice_.noteOn(top, 100, false);  // legato back to held note
        activeNote_.store(top, std::memory_order_relaxed);
    } else if (!sustain_) {
        voice_.release();
        activeNote_.store(-1, std::memory_order_relaxed);
    }
}

void SynthEngine::allNotesOff() {
    heldCount_ = 0;
    sustain_ = false;
    voice_.release();
    activeNote_.store(-1, std::memory_order_relaxed);
}

}  // namespace mw
