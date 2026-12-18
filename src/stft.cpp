#include "stft.h"

#include <cmath>
#include <numbers>

void fft(std::vector<cfloat>& a, bool inverse) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    // Twiddles from a table, not repeated multiplication, so float error stays ~1e-7.
    std::vector<cfloat> tw(n / 2);
    const double sign = inverse ? 1.0 : -1.0;
    for (size_t k = 0; k < n / 2; k++)
        tw[k] = std::polar(1.0f, float(sign * 2 * std::numbers::pi * double(k) / double(n)));
    for (size_t len = 2; len <= n; len <<= 1) {
        const size_t step = n / len;
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; k++) {
                cfloat u = a[i + k], v = a[i + k + len / 2] * tw[k * step];
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
    }
    if (inverse)
        for (auto& v : a) v /= float(n);
}

static std::vector<float> hann(int n) {
    std::vector<float> w(n);
    for (int i = 0; i < n; i++) w[i] = float(0.5 - 0.5 * std::cos(2 * std::numbers::pi * i / n));
    return w;
}

Spectrogram stft(const std::vector<float>& x, int n, int hop) {
    Spectrogram s{n, hop, int(x.size() / hop) + 1, n / 2 + 1, {}};
    s.data.resize(size_t(s.frames) * s.bins);
    const auto w = hann(n);
    std::vector<cfloat> buf(n);
    for (int f = 0; f < s.frames; f++) {
        const long start = long(f) * hop - n / 2;
        for (int i = 0; i < n; i++) {
            const long t = start + i;
            buf[i] = (t >= 0 && t < long(x.size())) ? x[t] * w[i] : 0.0f;
        }
        fft(buf, false);
        std::copy(buf.begin(), buf.begin() + s.bins, s.data.begin() + size_t(f) * s.bins);
    }
    return s;
}

std::vector<float> istft(const Spectrogram& s, const std::vector<float>& mask, size_t length) {
    std::vector<float> out(length, 0.0f), norm(length, 0.0f);
    const auto w = hann(s.n);
    std::vector<cfloat> buf(s.n);
    for (int f = 0; f < s.frames; f++) {
        const size_t row = size_t(f) * s.bins;
        for (int b = 0; b < s.bins; b++) buf[b] = s.data[row + b] * (mask.empty() ? 1.0f : mask[row + b]);
        for (int b = 1; b < s.n / 2; b++) buf[s.n - b] = std::conj(buf[b]);
        fft(buf, true);
        const long start = long(f) * s.hop - s.n / 2;
        for (int i = 0; i < s.n; i++) {
            const long t = start + i;
            if (t < 0 || t >= long(length)) continue;
            out[t] += buf[i].real() * w[i];
            norm[t] += w[i] * w[i];
        }
    }
    for (size_t i = 0; i < length; i++)
        if (norm[i] > 1e-8f) out[i] /= norm[i];
    return out;
}
