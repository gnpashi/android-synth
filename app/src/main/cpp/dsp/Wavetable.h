#pragma once

#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace mw {

// A wavetable is a set of single-cycle frames, each stored at kLevels band-limited mipmap levels.
// Level L contains harmonics 1 .. (kSize/2 >> L), so level 0 is full bandwidth and level 10 is a sine.
class Wavetable {
public:
    static constexpr int kSize = 2048;
    static constexpr int kLevels = 11;
    static constexpr int kStride = kSize + 1;  // +1 guard sample for interpolation wrap

    Wavetable(std::string name, int numFrames)
        : name_(std::move(name)),
          numFrames_(numFrames),
          data_(static_cast<size_t>(kLevels) * numFrames * kStride, 0.f) {}

    const std::string& name() const { return name_; }
    int numFrames() const { return numFrames_; }

    const float* frame(int level, int f) const {
        return data_.data() + (static_cast<size_t>(level) * numFrames_ + f) * kStride;
    }
    float* frameMut(int level, int f) {
        return data_.data() + (static_cast<size_t>(level) * numFrames_ + f) * kStride;
    }

    // Non-real-time sampling for visualisation: position 0..1, phase 0..1, full-bandwidth level.
    float sampleAt(float position, float phase) const {
        const float fpos = std::fmin(std::fmax(position, 0.f), 1.f) * static_cast<float>(numFrames_ - 1);
        const int f0 = static_cast<int>(fpos);
        const int f1 = f0 + 1 < numFrames_ ? f0 + 1 : f0;
        const float ff = fpos - static_cast<float>(f0);
        const float idx = (phase - std::floor(phase)) * kSize;
        const int i0 = static_cast<int>(idx) % kSize;
        const float fr = idx - std::floor(idx);
        const float* a = frame(0, f0);
        const float* b = frame(0, f1);
        const float va = a[i0] + (a[i0 + 1] - a[i0]) * fr;
        const float vb = b[i0] + (b[i0 + 1] - b[i0]) * fr;
        return va + (vb - va) * ff;
    }

    // Highest harmonic stored at a level.
    static int maxHarmonic(int level) { return (kSize / 2) >> level; }

    // Pick the most detailed level whose top harmonic stays below the alias limit.
    // inc is the phase increment in cycles/sample; aliasLimit is the max harmonic frequency as a
    // fraction of the sample rate (0.5 = Nyquist; a bit more lets aliases fold above audibility).
    static int levelFor(float inc, float aliasLimit) {
        if (inc <= 0.f) return 0;
        const float allowed = aliasLimit / inc;
        int level = 0;
        while (level < kLevels - 1 && static_cast<float>(maxHarmonic(level)) > allowed) ++level;
        return level;
    }

private:
    std::string name_;
    int numFrames_;
    std::vector<float> data_;
};

class WavetableBank {
public:
    // Generates all built-in tables. Takes tens of milliseconds; call once off the audio thread.
    void build();

    int size() const { return static_cast<int>(tables_.size()); }
    const Wavetable& get(int i) const { return *tables_[i]; }

private:
    std::vector<std::unique_ptr<Wavetable>> tables_;
};

}  // namespace mw
