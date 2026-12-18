#include "repair.h"

#include <algorithm>
#include <cmath>

void repairToSurroundings(const Spectrogram& s, const std::vector<float>& committed, std::vector<float>& mask,
                          int f0, int f1, int b0, int b1, int context) {
    auto idx = [&](int f, int b) { return size_t(f) * s.bins + b; };
    auto level = [&](int f, int b) { return std::abs(s.data[idx(f, b)]) * committed[idx(f, b)]; };
    auto touched = [&](int f, int b) { return mask[idx(f, b)] < committed[idx(f, b)]; };
    for (int b = b0; b <= b1; b++) {
        int lo = f0;
        while (lo <= f1 && !touched(lo, b)) lo++;
        if (lo > f1) continue;
        int hi = f1;
        while (!touched(hi, b)) hi--;
        // mean level of the untouched frames just before and after the span
        auto side = [&](int from, int to) {
            double sum = 0;
            int n = 0;
            for (int f = std::max(0, from); f <= std::min(s.frames - 1, to); f++, n++) sum += level(f, b);
            return n ? sum / n : -1.0;
        };
        double left = side(lo - context, lo - 1), right = side(hi + 1, hi + context);
        if (left < 0) left = right < 0 ? 0 : right;
        if (right < 0) right = left;
        for (int f = lo; f <= hi; f++) {
            const size_t i = idx(f, b);
            if (!touched(f, b) || committed[i] <= 0) continue;
            const double t = hi > lo ? double(f - lo) / (hi - lo) : 0.5;
            const double target = left + (right - left) * t;
            const double cur = level(f, b);
            const double g = cur > 1e-12 ? std::min(1.0, target / cur) : 1.0;
            const double strength = 1.0 - mask[i] / committed[i];
            mask[i] = float(committed[i] * (1.0 - strength * (1.0 - g)));
        }
    }
}
