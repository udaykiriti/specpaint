# Changelog

## 1. Spectral erase MVP
- STFT/ISTFT (2048-point Hann, hop 512) with an in-house radix-2 FFT; masked resynthesis keeps the original phase.
- Qt Widgets spectrogram view: one column per frame, scrollable, inferno-style dB colormap.
- Soft-edged erase brush with continuous strokes; per-stroke undo storing only the touched region.
- Playback from the view's left edge with a moving playhead; save as float WAV.
- Tests: STFT round trip, band erase removes a tone and leaves another intact, WAV save/load round trip.

## 2. MIT license
- Added LICENSE (MIT) and a license note in the README.

## 3. Harmonic brush, A/B, log axis, theme, screenshots
- Shift+drag erases a tone and its harmonics (Harmonics setting, default 10); each harmonic gets the same width in Hz, capped so neighbours never merge.
- Depth setting: partial attenuation (6 to 120 dB) instead of only full erase.
- A/B toggle (B) switches between original and edit during playback at the same position.
- Log frequency axis (default, L toggles) with a soft knee so the lowest bins do not fill the view; log rows show the loudest bin they cover.
- Time zoom (Ctrl+wheel); short clips fill the window; brush preview under the cursor; drag and drop and a file argument.
- Minimal dark style sheet (src/style.qss, compiled in as a Qt resource).
- MainWindow moved to its own files; `shots` tool renders docs/ screenshots and a demo clip and runs as the `ui_strokes` test.
