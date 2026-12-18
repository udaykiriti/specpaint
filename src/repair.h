#pragma once
#include "stft.h"

// Spectral repair, "attenuate to surroundings" style. Inside frames [f0, f1] x bins [b0, b1],
// a cell the last stroke touched (mask < committed) is pulled down to the level its bin has
// just outside the touched span (up to `context` untouched frames each side, interpolated
// across the span). Never boosts, keeps the original phase, so the result is still a gain mask.
// Stroke strength 1 - mask/committed scales how far each cell moves toward that level.
void repairToSurroundings(const Spectrogram& s, const std::vector<float>& committed, std::vector<float>& mask,
                          int f0, int f1, int b0, int b1, int context = 4);
