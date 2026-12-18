# specpaint

A spectral audio editor for Linux (Qt 6 Widgets, C++20). Open a sound, see its spectrogram, and paint over what you want gone: a cough, a click, mains hum, a phone ring. Then play or save the result.

| Before | After: hum removed with one Shift-stroke, cough and click painted out |
|---|---|
| ![before](docs/before.png) | ![after](docs/after.png) |

The ellipses in the second shot are the harmonic brush preview: one Shift-drag erases a tone and its harmonics, each with the same width in Hz so the music between them survives.

## Why it sounds clean

Strokes scale STFT magnitudes and keep the original phase, so the edit resynthesizes without the metallic artifacts of phase reconstruction. Brush edges are soft so strokes do not click.

## Features

- **Harmonic brush** (Shift+drag): removes hum, whine or a whistle with all its overtones in one stroke.
- **Depth**: 120 dB erases; 6 to 20 dB tames a sound without leaving a hole.
- **A/B** (B): switch between original and edit while playing, at the same position.
- **Log frequency axis** (L): octaves get equal height, so hum and voices are not squashed.
- Zoom (Ctrl+wheel), short clips fill the window; per-stroke undo; drag and drop or `specpaint file.wav`.

## Build

    cmake -S . -B build -G Ninja
    cmake --build build -j4
    ctest --test-dir build
    ./build/specpaint docs/demo.wav

Needs Qt 6.5+. Decoding, playback and WAV writing use the bundled `third_party/miniaudio.h`; the FFT is built in.

## Keys

| Key | Action |
|---|---|
| Ctrl+O / drop a file | open WAV, FLAC or MP3 (mixed to mono) |
| Drag / Shift+drag | erase / erase with harmonics |
| Ctrl+Z | undo a stroke |
| Space | play or stop from the left edge of the view |
| B | A/B original vs edit |
| L | log or linear frequency axis |
| Ctrl+wheel | zoom time |
| Ctrl+S | save as 32-bit float WAV |

## Screenshots

`./build/shots docs` regenerates `docs/demo.wav` and both screenshots by driving the real window offscreen with synthetic strokes. The same run is a ctest (`ui_strokes`) that fails if strokes do not erase or undo does not restore.

## License

MIT, see [LICENSE](LICENSE). Bundles [miniaudio](https://miniaud.io) (public domain / MIT-0).
