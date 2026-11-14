#include "SynthEngine.h"

#include <android/log.h>

#include <algorithm>
#include <chrono>

#include "util/Denormals.h"

#define LOG_TAG "MorphwaveEngine"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace mw {

SynthEngine::SynthEngine() { LOGI("Engine created with %d wavetables", core_.bank().size()); }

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

    core_.prepare(static_cast<float>(stream_->getSampleRate()));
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

void SynthEngine::logDiagnostics() {
    const int count = core_.nonFiniteCount();
    if (count != loggedNonFinite_) {
        static const char* kStages[] = {"?", "voices", "delay", "reverb"};
        const int pid = core_.lastParamId();
        LOGE("Non-finite audio detected x%d in %s (last param changed: %s)", count - loggedNonFinite_,
             kStages[std::clamp(core_.nonFiniteStage(), 0, 3)],
             pid >= 0 && pid < kParamCount ? kParamInfo[pid].key : "none");
        loggedNonFinite_ = count;
    }
    for (int cc = 0; cc < 128; ++cc) {
        const int c = core_.ccCount(cc);
        if (c != loggedCc_[cc]) {
            LOGI("MIDI CC %d received x%d", cc, c - loggedCc_[cc]);
            loggedCc_[cc] = c;
        }
    }
}

EngineStats SynthEngine::stats() {
    logDiagnostics();  // UI thread, never the audio callback
    EngineStats s;
    s.cpuLoad = cpuLoad_.load(std::memory_order_relaxed);
    s.midiEvents = static_cast<float>(midiReader_.eventCount());
    s.activeNote = static_cast<float>(core_.activeNote());
    s.activeVoices = static_cast<float>(core_.activeVoices());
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
    while (midiQueue_.pop(e)) core_.handleEvent(e);
    while (uiQueue_.pop(e)) core_.handleEvent(e);

    auto* out = static_cast<float*>(audioData);
    const int channels = stream->getChannelCount();
    float left[kMaxBlock];
    float right[kMaxBlock];
    int done = 0;
    while (done < numFrames) {
        const int n = std::min(kMaxBlock, numFrames - done);
        core_.renderBlock(left, right, n);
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
    const double budget = static_cast<double>(numFrames) / core_.sampleRate();
    const float load = static_cast<float>(elapsed / budget);
    const float prev = cpuLoad_.load(std::memory_order_relaxed);
    cpuLoad_.store(prev + (load - prev) * 0.05f, std::memory_order_relaxed);
    return oboe::DataCallbackResult::Continue;
}

}  // namespace mw
