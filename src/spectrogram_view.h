#pragma once
#include "stft.h"

#include <QImage>
#include <QRect>
#include <QWidget>

// One pixel column per STFT frame; bins are scaled to the widget height (low freq at bottom).
// Left-drag paints an erase brush into a gain mask over the spectrogram.
class SpectrogramView : public QWidget {
    Q_OBJECT
public:
    explicit SpectrogramView(QWidget* parent = nullptr);
    void setSpectrogram(Spectrogram s);
    const Spectrogram& spectrogram() const { return spec_; }
    const std::vector<float>& mask() const { return mask_; }
    void setBrushRadius(int px) { radius_ = px; }
    void setPlayhead(int frame);
    bool undo();

signals:
    void edited();
    void hovered(int frame, int bin);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;

private:
    struct UndoStep {
        QRect box;  // x = frame, y = bin
        std::vector<float> old;
    };
    void renderColumns(int f0, int f1);
    void stamp(QPointF p);
    int binAtY(double y) const;
    double yOfBin(int b) const;

    Spectrogram spec_;
    std::vector<float> mask_;
    std::vector<float> committed_;  // mask_ as of the last finished stroke; source of undo data
    std::vector<UndoStep> undo_;
    QImage image_;
    float floorDb_ = -90, rangeDb_ = 90;
    int radius_ = 12, playhead_ = -1;
    bool stroking_ = false;
    QPointF last_;
    QRect strokeBox_;
};
