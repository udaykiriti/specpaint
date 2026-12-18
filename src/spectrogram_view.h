#pragma once
#include "stft.h"

#include <QImage>
#include <QRect>
#include <QWidget>

// zoom_ pixels per STFT frame; bins are scaled to the widget height (low freq at bottom),
// linearly or on a log axis. Left-drag paints an erase brush into a gain mask;
// Shift+drag also erases every harmonic of the frequency under the cursor.
class SpectrogramView : public QWidget {
    Q_OBJECT
public:
    explicit SpectrogramView(QWidget* parent = nullptr);
    void setSpectrogram(Spectrogram s);
    const Spectrogram& spectrogram() const { return spec_; }
    const std::vector<float>& mask() const { return mask_; }
    void setBrushRadius(int px) { radius_ = px; }
    void setDepthDb(int db);
    void setLogScale(bool on);
    void setHarmonics(int n) { harmonics_ = n; }
    void setRepairMode(bool on) { repair_ = on; }
    void setZoom(double pxPerFrame);
    double zoom() const { return zoom_; }
    void setPlayhead(int frame);
    bool undo();
    bool redo();
    double yOfBin(double bin) const;  // continuous bin index -> widget y

signals:
    void edited();
    void hovered(int frame, int bin);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    struct UndoStep {
        QRect box;  // x = frame, y = bin
        std::vector<float> old;
    };
    void swapStep(UndoStep& step);
    void buildRows();
    void renderColumns(int f0, int f1);
    // One brush imprint. halfBins == 0: a radius_ circle in pixels. Otherwise the vertical
    // extent is +-halfBins around bin, so every harmonic gets the same width in Hz.
    struct Dab {
        QPointF c;
        double bin = 0, halfBins = 0;
    };
    void stamp(const Dab& d);
    std::vector<Dab> dabs(QPointF p, bool harmonic) const;
    void updateAround(QPointF p);
    double posOfBin(double bin) const;  // 0 = bottom, 1 = top
    double binOfPos(double pos) const;
    int binAtY(double y) const;

    Spectrogram spec_;
    std::vector<float> mask_;
    std::vector<float> committed_;  // mask_ as of the last finished stroke; source of undo data
    std::vector<UndoStep> undo_, redo_;
    std::vector<int> rowLo_, rowHi_;  // image row -> bin range [lo, hi) it shows
    QImage image_;
    float floorDb_ = -90, rangeDb_ = 90, floorGain_ = 0;
    double zoom_ = 1;
    int radius_ = 12, playhead_ = -1, harmonics_ = 10;
    bool logScale_ = true, repair_ = false, stroking_ = false, harmonic_ = false, hover_ = false, hoverShift_ = false;
    QPointF last_, hoverPos_;
    QRect strokeBox_;
};
