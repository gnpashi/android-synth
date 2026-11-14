#pragma once

#include <complex>

namespace mw {

// In-place iterative radix-2 FFT. n must be a power of two.
// Inverse transform is scaled by 1/n. Only used off the audio thread (table generation).
void fft(std::complex<double>* data, int n, bool inverse);

}  // namespace mw
