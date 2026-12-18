#include "spectrogram_view.h"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <array>
#include <cmath>

static const std::array<QRgb, 256>& colormap() {
    static const std::array<QRgb, 256> lut = [] {
        const float stops[5][3] = {{0, 0, 4}, {87, 16, 110}, {188, 55, 84}, {249, 142, 9}, {252, 255, 164}};
        std::array<QRgb, 256> t{};
        for (int i = 0; i < 256; i++) {
            const float x = i / 255.0f * 4;
            const int k = std::min(int(x), 3);
            const float u = x - k;
            auto c = [&](int j) { return int(stops[k][j] + (stops[k + 1][j] - stops[k][j]) * u); };
            t[i] = qRgb(c(0), c(1), c(2));
        }
        return t;
    }();
    return lut;
}

SpectrogramView::SpectrogramView(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
}

void SpectrogramView::setSpectrogram(Spectrogram s) {
    spec_ = std::move(s);
    mask_.assign(spec_.data.size(), 1.0f);
    committed_ = mask_;
    undo_.clear();
    float peak = 1e-9f;
    for (const auto& c : spec_.data) peak = std::max(peak, std::abs(c));
    floorDb_ = 20 * std::log10(peak) - rangeDb_;
    image_ = QImage(spec_.frames, spec_.bins, QImage::Format_RGB32);
    renderColumns(0, spec_.frames - 1);
    setMinimumWidth(spec_.frames);
    setMaximumWidth(spec_.frames);
    update();
}

void SpectrogramView::renderColumns(int f0, int f1) {
    const auto& lut = colormap();
    for (int b = 0; b < spec_.bins; b++) {
        auto* line = reinterpret_cast<QRgb*>(image_.scanLine(spec_.bins - 1 - b));
        for (int f = f0; f <= f1; f++) {
            const size_t i = size_t(f) * spec_.bins + b;
            const float db = 20 * std::log10(std::abs(spec_.data[i]) * mask_[i] + 1e-9f);
            line[f] = lut[std::clamp(int((db - floorDb_) / rangeDb_ * 255), 0, 255)];
        }
    }
}

int SpectrogramView::binAtY(double y) const {
    return std::clamp(int((height() - y) / height() * spec_.bins), 0, spec_.bins - 1);
}

double SpectrogramView::yOfBin(int b) const { return height() - (b + 0.5) * height() / spec_.bins; }

void SpectrogramView::setPlayhead(int frame) {
    const int old = playhead_;
    playhead_ = frame;
    update(QRect(old - 1, 0, 3, height()));
    update(QRect(frame - 1, 0, 3, height()));
}

void SpectrogramView::paintEvent(QPaintEvent* e) {
    QPainter p(this);
    if (image_.isNull()) {
        p.fillRect(rect(), Qt::black);
        p.setPen(Qt::gray);
        p.drawText(rect(), Qt::AlignCenter, tr("Open an audio file (Ctrl+O)"));
        return;
    }
    const QRect r = e->rect();
    const double sy = double(spec_.bins) / height();
    p.drawImage(QRectF(r), image_, QRectF(r.x(), r.y() * sy, r.width(), r.height() * sy));
    if (playhead_ >= 0) {
        p.setPen(Qt::cyan);
        p.drawLine(playhead_, 0, playhead_, height());
    }
}

void SpectrogramView::stamp(QPointF c) {
    const int f0 = std::max(0, int(c.x()) - radius_), f1 = std::min(spec_.frames - 1, int(c.x()) + radius_);
    const int b0 = binAtY(c.y() + radius_), b1 = binAtY(c.y() - radius_);
    if (f0 > f1) return;
    for (int f = f0; f <= f1; f++)
        for (int b = b0; b <= b1; b++) {
            const double d = std::hypot(f - c.x(), yOfBin(b) - c.y()) / radius_;
            if (d >= 1) continue;
            // full erase in the inner half, soft ramp to the edge so strokes do not click
            const float g = d < 0.5 ? 0.0f : float((d - 0.5) / 0.5);
            float& m = mask_[size_t(f) * spec_.bins + b];
            m = std::min(m, g);
        }
    strokeBox_ |= QRect(f0, b0, f1 - f0 + 1, b1 - b0 + 1);
    renderColumns(f0, f1);
    update(QRect(f0, 0, f1 - f0 + 1, height()));
}

void SpectrogramView::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || image_.isNull()) return;
    stroking_ = true;
    strokeBox_ = QRect();
    last_ = e->position();
    stamp(last_);
}

void SpectrogramView::mouseMoveEvent(QMouseEvent* e) {
    if (!image_.isNull()) emit hovered(std::clamp(int(e->position().x()), 0, spec_.frames - 1), binAtY(e->position().y()));
    if (!stroking_) return;
    // fill the gap between mouse events so fast strokes stay continuous
    const QPointF to = e->position();
    const double dist = std::hypot(to.x() - last_.x(), to.y() - last_.y());
    const int steps = std::max(1, int(dist / std::max(1.0, radius_ / 3.0)));
    for (int i = 1; i <= steps; i++) stamp(last_ + (to - last_) * (double(i) / steps));
    last_ = to;
}

void SpectrogramView::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || !stroking_) return;
    stroking_ = false;
    if (strokeBox_.isEmpty()) return;
    UndoStep step{strokeBox_, {}};
    step.old.reserve(size_t(strokeBox_.width()) * strokeBox_.height());
    for (int f = strokeBox_.left(); f <= strokeBox_.right(); f++)
        for (int b = strokeBox_.top(); b <= strokeBox_.bottom(); b++) {
            const size_t i = size_t(f) * spec_.bins + b;
            step.old.push_back(committed_[i]);
            committed_[i] = mask_[i];
        }
    undo_.push_back(std::move(step));
    if (undo_.size() > 200) undo_.erase(undo_.begin());
    emit edited();
}

bool SpectrogramView::undo() {
    if (undo_.empty() || stroking_) return false;
    const UndoStep step = std::move(undo_.back());
    undo_.pop_back();
    size_t k = 0;
    for (int f = step.box.left(); f <= step.box.right(); f++)
        for (int b = step.box.top(); b <= step.box.bottom(); b++) {
            const size_t i = size_t(f) * spec_.bins + b;
            mask_[i] = committed_[i] = step.old[k++];
        }
    renderColumns(step.box.left(), step.box.right());
    update(QRect(step.box.left(), 0, step.box.width(), height()));
    emit edited();
    return true;
}
