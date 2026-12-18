#pragma once
#include <complex>
#include <cstddef>
#include <vector>

using cfloat = std::complex<float>;

// In-place radix-2 FFT; a.size() must be a power of two.
void fft(std::vector<cfloat>& a, bool inverse);

struct Spectrogram {
    int n = 0, hop = 0, frames = 0, bins = 0;  // bins = n/2 + 1
    std::vector<cfloat> data;                  // frames * bins, frame-major
    const cfloat& at(int f, int b) const { return data[size_t(f) * bins + b]; }
};

// Centered Hann-window STFT: frame f covers samples [f*hop - n/2, f*hop + n/2).
Spectrogram stft(const std::vector<float>& x, int n = 2048, int hop = 512);

// Inverse STFT with an optional real gain mask (frames * bins, empty = unity).
// Masking keeps the original phase, so attenuation resynthesizes cleanly.
std::vector<float> istft(const Spectrogram& s, const std::vector<float>& mask, size_t length);
