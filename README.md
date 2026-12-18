# specpaint

A spectral audio editor for Linux (Qt 6 Widgets, C++20). Open a sound, see its spectrogram, and paint over the parts you want gone (a cough, a hum, a phone ring), then play or save the result.

Erasing scales STFT magnitudes and keeps the original phase, so edited audio resynthesizes without the metallic sound of phase reconstruction.

## Build

    cmake -S . -B build -G Ninja
    cmake --build build -j4
    ctest --test-dir build
    ./build/specpaint

Needs Qt 6.5+. Audio decoding, playback and WAV writing use the bundled `third_party/miniaudio.h`; the FFT is built in.

## Use

- Ctrl+O: open WAV, FLAC or MP3 (mixed down to mono)
- Left-drag: erase; brush size in the toolbar
- Ctrl+Z: undo a stroke
- Space: play the edited audio from the left edge of the view
- Ctrl+S: save as 32-bit float WAV

## License

MIT, see [LICENSE](LICENSE). Bundles [miniaudio](https://miniaud.io) (public domain / MIT-0).
