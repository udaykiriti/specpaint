#include "audio.h"
#include "stft.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <random>

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            std::exit(1);                                                    \
        }                                                                    \
    } while (0)

int main() {
    // 1. Round trip without a mask reproduces the input, including odd lengths and the edges.
    std::mt19937 rng(1);
    std::uniform_real_distribution<float> u(-1, 1);
    std::vector<float> x(10007);
    for (auto& v : x) v = u(rng);
    const auto y = istft(stft(x), {}, x.size());
    float err = 0;
    for (size_t i = 0; i < x.size(); i++) err = std::max(err, std::abs(x[i] - y[i]));
    std::printf("round-trip max error %g\n", err);
    CHECK(err < 1e-4f);

    // 2. Masking a band removes a 5 kHz tone and leaves a 1 kHz tone intact.
    const double sr = 44100;
    std::vector<float> tone(44100);
    for (size_t i = 0; i < tone.size(); i++)
        tone[i] = float(0.5 * std::sin(2 * std::numbers::pi * 1000 * i / sr) + 0.5 * std::sin(2 * std::numbers::pi * 5000 * i / sr));
    const auto s = stft(tone);
    std::vector<float> mask(s.data.size(), 1.0f);
    const int hi = int(std::lround(5000 * s.n / sr)), lo = int(std::lround(1000 * s.n / sr));
    for (int f = 0; f < s.frames; f++)
        for (int b = hi - 6; b <= hi + 6; b++) mask[size_t(f) * s.bins + b] = 0;
    const auto t = stft(istft(s, mask, tone.size()));
    const int mid = s.frames / 2;
    const float hiRatio = std::abs(t.at(mid, hi)) / std::abs(s.at(mid, hi));
    const float loRatio = std::abs(t.at(mid, lo)) / std::abs(s.at(mid, lo));
    std::printf("5 kHz kept %g, 1 kHz kept %g\n", hiRatio, loRatio);
    CHECK(hiRatio < 0.01f);
    CHECK(std::abs(loRatio - 1) < 0.01f);
    // 3. WAV save then load returns the same samples and rate.
    const char* wav = "test_roundtrip.wav";
    CHECK(saveWav(wav, x, 48000));
    std::vector<float> back;
    unsigned rate = 0;
    std::string loadErr;
    CHECK(loadMono(wav, back, rate, loadErr));
    CHECK(rate == 48000 && back.size() == x.size());
    for (size_t i = 0; i < x.size(); i++) CHECK(back[i] == x[i]);
    std::remove(wav);
    std::puts("ok");
}
