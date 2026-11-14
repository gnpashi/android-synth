#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace mw {

// Stereo ping-pong delay. Delay time glides smoothly (tape-style) when changed, so turning the
// time knob never clicks. The feedback path is damped and soft-limited so it can't run away.
class PingPongDelay {
public:
    // Allocates; call off the audio thread.
    void prepare(float sampleRate, float maxSeconds) {
        sampleRate_ = sampleRate;
        size_ = static_cast<int>(sampleRate * maxSeconds) + 4;
        left_.assign(size_, 0.f);
        right_.assign(size_, 0.f);
        write_ = 0;
        timeCoef_ = 1.f - std::exp(-1.f / (0.08f * sampleRate));
        dampCoef_ = 1.f - std::exp(-2.f * static_cast<float>(M_PI) * 5000.f / sampleRate);
        lpL_ = lpR_ = 0.f;
        timeSamples_ = -1.f;
    }

    // In-place on L/R. time in seconds, feedback 0..0.95, mix 0..1 — all per sample.
    template <typename TimeFn, typename FeedbackFn, typename MixFn>
    void process(float* L, float* R, int n, TimeFn time, FeedbackFn feedback, MixFn mix) {
        if (size_ == 0) return;
        for (int i = 0; i < n; ++i) {
            const float target = std::clamp(time(i) * sampleRate_, 1.f, static_cast<float>(size_ - 3));
            if (timeSamples_ < 0.f) timeSamples_ = target;
            timeSamples_ += (target - timeSamples_) * timeCoef_;

            const float dl = read(left_, timeSamples_);
            const float dr = read(right_, timeSamples_);
            lpL_ += (dl - lpL_) * dampCoef_;
            lpR_ += (dr - lpR_) * dampCoef_;

            const float fb = feedback(i);
            const float in = 0.5f * (L[i] + R[i]);
            // Input enters on the left; each repeat bounces to the other side.
            left_[write_] = softLimit(in + fb * lpR_);
            right_[write_] = softLimit(fb * lpL_);
            if (++write_ >= size_) write_ = 0;

            const float m = mix(i);
            L[i] += dl * m;
            R[i] += dr * m;
        }
    }

    void clear() {
        std::fill(left_.begin(), left_.end(), 0.f);
        std::fill(right_.begin(), right_.end(), 0.f);
        lpL_ = lpR_ = 0.f;
    }

private:
    float read(const std::vector<float>& buf, float delay) const {
        // Integer and fractional parts are split before wrapping, so float rounding can never
        // produce an index equal to size_.
        const int whole = static_cast<int>(delay);
        const float f = delay - static_cast<float>(whole);
        int i1 = write_ - whole;      // newer sample
        if (i1 < 0) i1 += size_;
        int i0 = i1 - 1;              // older sample
        if (i0 < 0) i0 += size_;
        return buf[i1] + (buf[i0] - buf[i1]) * f;
    }

    static float softLimit(float x) { return std::fabs(x) < 0.8f ? x : std::tanh(x); }

    std::vector<float> left_, right_;
    int size_ = 0;
    int write_ = 0;
    float sampleRate_ = 48000.f;
    float timeSamples_ = -1.f;
    float timeCoef_ = 0.f;
    float dampCoef_ = 0.5f;
    float lpL_ = 0.f, lpR_ = 0.f;
};

}  // namespace mw
