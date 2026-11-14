#include "Wavetable.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <functional>

#include "Fft.h"

namespace mw {
namespace {

using cd = std::complex<double>;
constexpr int N = Wavetable::kSize;
constexpr int kHalf = N / 2;

// Spectrum of one frame, laid out like a size-N FFT of a real signal.
struct Spectrum {
    std::vector<cd> bins = std::vector<cd>(N, cd(0.0, 0.0));

    // Adds amp * cos(2*pi*h*t + phase).
    void add(int h, double amp, double phase) {
        if (h <= 0 || h >= kHalf) return;
        // std::polar requires a non-negative magnitude (negative gives NaN): flip the phase instead.
        if (amp < 0.0) {
            amp = -amp;
            phase += M_PI;
        }
        const cd c = std::polar(amp * N * 0.5, phase);
        bins[h] += c;
        bins[N - h] += std::conj(c);
    }
    void addSine(int h, double amp) { add(h, amp, -M_PI / 2.0); }
};

// Time-domain shape sampled at 4x, transformed, keeping only harmonics that fit in N.
// Oversampling keeps the discontinuities of naive shapes from folding into the kept bins.
Spectrum fromTime(const std::function<double(double)>& shape) {
    constexpr int kOs = 4;
    constexpr int M = N * kOs;
    std::vector<cd> buf(M);
    for (int i = 0; i < M; ++i) buf[i] = cd(shape(static_cast<double>(i) / M), 0.0);
    fft(buf.data(), M, false);
    Spectrum s;
    const double scale = 1.0 / kOs;
    for (int h = 1; h < kHalf; ++h) {
        s.bins[h] = buf[h] * scale;
        s.bins[N - h] = buf[M - h] * scale;
    }
    return s;
}

// Writes all mip levels of one frame from its spectrum. DC is always removed.
// All levels share the gain that normalises level 0 to a peak of 1.
void writeFrame(Wavetable& wt, int frameIndex, const Spectrum& spec) {
    std::vector<cd> work(N);
    double gain = 1.0;
    for (int level = 0; level < Wavetable::kLevels; ++level) {
        const int maxH = Wavetable::maxHarmonic(level);
        std::fill(work.begin(), work.end(), cd(0.0, 0.0));
        for (int h = 1; h <= maxH && h < kHalf; ++h) {
            work[h] = spec.bins[h];
            work[N - h] = spec.bins[N - h];
        }
        fft(work.data(), N, true);
        if (level == 0) {
            double peak = 0.0;
            for (const cd& v : work) peak = std::max(peak, std::fabs(v.real()));
            gain = peak > 1e-9 ? 1.0 / peak : 1.0;
        }
        float* dst = wt.frameMut(level, frameIndex);
        for (int i = 0; i < N; ++i) dst[i] = static_cast<float>(work[i].real() * gain);
        dst[N] = dst[0];
    }
}

double frac(double x) { return x - std::floor(x); }

std::unique_ptr<Wavetable> makeBasic() {
    // sine -> triangle -> saw -> square
    auto wt = std::make_unique<Wavetable>("Basic", 4);
    Spectrum sine, tri, saw, square;
    sine.addSine(1, 1.0);
    for (int h = 1; h < kHalf; ++h) {
        saw.addSine(h, (h % 2 ? 1.0 : -1.0) / h);
        if (h % 2) {
            square.addSine(h, 1.0 / h);
            tri.addSine(h, (((h - 1) / 2) % 2 ? -1.0 : 1.0) / (static_cast<double>(h) * h));
        }
    }
    writeFrame(*wt, 0, sine);
    writeFrame(*wt, 1, tri);
    writeFrame(*wt, 2, saw);
    writeFrame(*wt, 3, square);
    return wt;
}

std::unique_ptr<Wavetable> makePwm() {
    constexpr int kFrames = 16;
    auto wt = std::make_unique<Wavetable>("PWM", kFrames);
    for (int f = 0; f < kFrames; ++f) {
        const double w = 0.5 - 0.45 * f / (kFrames - 1);  // duty 50% -> 5%
        Spectrum s;
        for (int h = 1; h < kHalf; ++h) {
            s.add(h, 4.0 / (M_PI * h) * std::sin(M_PI * h * w), -M_PI * h * w);
        }
        writeFrame(*wt, f, s);
    }
    return wt;
}

std::unique_ptr<Wavetable> makeHarmonicSweep() {
    constexpr int kFrames = 16;
    auto wt = std::make_unique<Wavetable>("Sweep", kFrames);
    for (int f = 0; f < kFrames; ++f) {
        const double t = static_cast<double>(f) / (kFrames - 1);
        const double top = 1.0 + t * t * 127.0;  // number of harmonics, rising quadratically
        Spectrum s;
        for (int h = 1; h < kHalf && h <= static_cast<int>(top) + 1; ++h) {
            // Soft edge on the highest harmonics so adjacent frames blend smoothly.
            const double edge = std::clamp(top + 1.0 - h, 0.0, 1.0);
            s.addSine(h, edge / std::sqrt(static_cast<double>(h)));
        }
        writeFrame(*wt, f, s);
    }
    return wt;
}

std::unique_ptr<Wavetable> makeVowels() {
    // Formant peaks (Hz) and gains for A, E, I, O, U, evaluated against a nominal 110 Hz voice.
    struct Vowel { double f[3]; double g[3]; };
    static constexpr Vowel kVowels[] = {
        {{800, 1150, 2900}, {1.0, 0.50, 0.25}},
        {{400, 1600, 2700}, {1.0, 0.35, 0.25}},
        {{300, 2300, 3000}, {1.0, 0.25, 0.20}},
        {{450, 800, 2830}, {1.0, 0.60, 0.15}},
        {{325, 700, 2530}, {1.0, 0.30, 0.10}},
    };
    constexpr double kF0 = 110.0;
    constexpr double kBandwidth = 120.0;
    auto wt = std::make_unique<Wavetable>("Vowels", 5);
    for (int v = 0; v < 5; ++v) {
        Spectrum s;
        for (int h = 1; h < 160; ++h) {
            const double fh = h * kF0;
            double amp = 0.15 / h;  // glottal tilt keeps the fundamental present
            for (int k = 0; k < 3; ++k) {
                const double d = (fh - kVowels[v].f[k]) / kBandwidth;
                amp += kVowels[v].g[k] * std::exp(-0.5 * d * d);
            }
            s.addSine(h, amp);
        }
        writeFrame(*wt, v, s);
    }
    return wt;
}

std::unique_ptr<Wavetable> makeSync() {
    constexpr int kFrames = 16;
    auto wt = std::make_unique<Wavetable>("Sync", kFrames);
    for (int f = 0; f < kFrames; ++f) {
        const double ratio = 1.0 + 7.0 * f / (kFrames - 1);
        writeFrame(*wt, f, fromTime([ratio](double t) { return 2.0 * frac(t * ratio) - 1.0; }));
    }
    return wt;
}

std::unique_ptr<Wavetable> makeFold() {
    constexpr int kFrames = 16;
    auto wt = std::make_unique<Wavetable>("Fold", kFrames);
    for (int f = 0; f < kFrames; ++f) {
        const double drive = 0.6 + 7.0 * f / (kFrames - 1);
        writeFrame(*wt, f, fromTime([drive](double t) {
            return std::sin(M_PI * 0.5 * drive * std::sin(2.0 * M_PI * t));
        }));
    }
    return wt;
}

}  // namespace

void WavetableBank::build() {
    tables_.clear();
    tables_.push_back(makeBasic());
    tables_.push_back(makePwm());
    tables_.push_back(makeHarmonicSweep());
    tables_.push_back(makeVowels());
    tables_.push_back(makeSync());
    tables_.push_back(makeFold());
}

}  // namespace mw
