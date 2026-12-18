# Changelog

## 1. Spectral erase MVP
- STFT/ISTFT (2048-point Hann, hop 512) with an in-house radix-2 FFT; masked resynthesis keeps the original phase.
- Qt Widgets spectrogram view: one column per frame, scrollable, inferno-style dB colormap.
- Soft-edged erase brush with continuous strokes; per-stroke undo storing only the touched region.
- Playback from the view's left edge with a moving playhead; save as float WAV.
- Tests: STFT round trip, band erase removes a tone and leaves another intact, WAV save/load round trip.

## 2. MIT license
- Added LICENSE (MIT) and a license note in the README.
