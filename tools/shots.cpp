// Renders README screenshots offscreen by driving the real window with synthetic mouse strokes.
// Doubles as a UI smoke test: exits non-zero if strokes do not erase or undo does not restore.
#include "audio.h"
#include "mainwindow.h"
#include "spectrogram_view.h"

#include <QApplication>
#include <QDir>
#include <QMouseEvent>
#include <QSpinBox>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <random>

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                                     \
        }                                                                                 \
    } while (0)

// A short melody with mains hum, a cough-like burst and a click: the messes specpaint is for.
static std::vector<float> makeDemo(unsigned sr) {
    const double pi = std::numbers::pi;
    const double notes[] = {220, 277.18, 329.63, 440, 329.63, 277.18, 246.94, 220};
    std::mt19937 rng(7);
    std::normal_distribution<float> noise(0, 1);
    std::vector<float> x(size_t(6.0 * sr));
    for (size_t i = 0; i < x.size(); i++) {
        const double t = double(i) / sr;
        const int k = int(t / 0.75);
        const double tn = t - k * 0.75, f0 = notes[k % 8];
        const double env = std::min(1.0, tn / 0.02) * std::exp(-2.5 * tn);
        double v = 0;
        for (int h = 1; h <= 8; h++) v += env * 0.25 / h * std::sin(2 * pi * f0 * h * t);
        for (int h = 1; h <= 8; h++) v += 0.03 / h * std::sin(2 * pi * 60 * h * t);
        if (t > 3.0 && t < 3.25) v += 0.4 * noise(rng) * std::sin(pi * (t - 3.0) / 0.25);
        if (t > 4.6 && t < 4.602) v += 0.8 * noise(rng);
        x[i] = float(0.6 * v);
    }
    return x;
}

static void send(QWidget* w, QEvent::Type type, QPointF p, Qt::MouseButton button, Qt::MouseButtons buttons,
                 Qt::KeyboardModifiers mods) {
    QMouseEvent e(type, p, w->mapToGlobal(p), button, buttons, mods);
    QApplication::sendEvent(w, &e);
}

static void drag(QWidget* w, QPointF a, QPointF b, Qt::KeyboardModifiers mods = Qt::NoModifier) {
    send(w, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton, mods);
    for (int i = 1; i <= 60; i++) send(w, QEvent::MouseMove, a + (b - a) * (i / 60.0), Qt::NoButton, Qt::LeftButton, mods);
    send(w, QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::NoButton, mods);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: shots <output dir>\n");
        return 2;
    }
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    QDir out(QString::fromLocal8Bit(argv[1]));
    out.mkpath(".");

    const unsigned sr = 22050;
    const QString wav = out.filePath("demo.wav");
    CHECK(saveWav(wav.toStdString(), makeDemo(sr), sr));

    MainWindow w;
    w.resize(1100, 620);
    w.show();
    app.processEvents();
    CHECK(w.loadFile(wav));
    app.processEvents();
    CHECK(w.grab().save(out.filePath("before.png")));

    auto* v = w.findChild<SpectrogramView*>();
    CHECK(v);
    const auto& s = v->spectrogram();
    auto xAt = [&](double sec) { return sec * sr / s.hop * v->zoom(); };

    // Shift+drag along the 60 Hz hum erases it and all its harmonics in one stroke.
    const double humY = v->yOfBin(60.0 * s.n / sr + 0.5);
    drag(v, {1, humY}, {v->width() - 1.0, humY}, Qt::ShiftModifier);
    // A wide vertical stroke removes the cough; a thin one removes the click.
    w.findChild<QSpinBox*>("brush")->setValue(30);
    drag(v, {xAt(3.125), 0}, {xAt(3.125), double(v->height())});
    w.findChild<QSpinBox*>("brush")->setValue(8);
    drag(v, {xAt(4.601), 0}, {xAt(4.601), double(v->height())});
    w.findChild<QSpinBox*>("brush")->setValue(12);

    const auto erased = std::count_if(v->mask().begin(), v->mask().end(), [](float m) { return m < 0.01f; });
    std::printf("erased cells: %lld\n", (long long)erased);
    CHECK(erased > 1000);

    // Hover with Shift over the 4th harmonic so the screenshot shows the harmonic brush preview.
    send(v, QEvent::MouseMove, {xAt(1.4), v->yOfBin(120.0 * s.n / sr + 0.5)}, Qt::NoButton, Qt::NoButton, Qt::ShiftModifier);
    app.processEvents();
    CHECK(w.grab().save(out.filePath("after.png")));

    for (int i = 0; i < 3; i++) CHECK(v->undo());
    CHECK(!v->undo());
    CHECK(std::all_of(v->mask().begin(), v->mask().end(), [](float m) { return m == 1.0f; }));
    std::printf("wrote %s\n", qPrintable(out.absolutePath()));
    return 0;
}
