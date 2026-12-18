#include "audio.h"
#include "repair.h"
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
    // 3. Stereo WAV save then load returns the same samples, channels and rate.
    const char* wav = "test_roundtrip.wav";
    Channels stereo{x, std::vector<float>(x.rbegin(), x.rend())};
    CHECK(saveWav(wav, stereo, 48000));
    Channels back;
    unsigned rate = 0;
    std::string loadErr;
    CHECK(loadAudio(wav, back, rate, loadErr));
    CHECK(rate == 48000 && back.size() == 2 && back[1].size() == x.size());
    CHECK(back == stereo);
    std::remove(wav);

    // 4. Repair over a noise burst keeps a steady tone at its level and removes the burst
    //    instead of leaving a hole.
    std::vector<float> bed(44100);
    for (size_t i = 0; i < bed.size(); i++) {
        bed[i] = float(0.3 * std::sin(2 * std::numbers::pi * 1000 * i / sr));
        if (i > 20000 && i < 24000) bed[i] += 0.5f * u(rng);
    }
    const auto r = stft(bed);
    std::vector<float> committed(r.data.size(), 1.0f), rmask = committed;
    const int bf0 = 20000 / r.hop - 1, bf1 = 24000 / r.hop + 2;  // frames that see the burst, plus margin
    for (int f = bf0; f <= bf1; f++)
        for (int b = 0; b < r.bins; b++) rmask[size_t(f) * r.bins + b] = 0;  // a full-strength stroke
    repairToSurroundings(r, committed, rmask, bf0, bf1, 0, r.bins - 1);
    const int bm = (bf0 + bf1) / 2, noiseBin = int(std::lround(7000 * r.n / sr));
    const float toneKept = std::abs(r.at(bm, lo)) * rmask[size_t(bm) * r.bins + lo] / std::abs(r.at(bf0 - 6, lo));
    const float noiseLeft = rmask[size_t(bm) * r.bins + noiseBin];
    std::printf("repair: tone at %g of its level, burst gain %g\n", toneKept, noiseLeft);
    CHECK(std::abs(toneKept - 1) < 0.1f);
    CHECK(noiseLeft < 0.01f);
    std::puts("ok");
}
