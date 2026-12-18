#include "spectrogram_view.h"

#include "repair.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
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

// Distance from v to the interval [lo, hi], 0 inside.
static double spanDist(double v, double lo, double hi) { return v < lo ? lo - v : v > hi ? v - hi : 0.0; }

SpectrogramView::SpectrogramView(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
}

void SpectrogramView::setSpectrogram(Spectrogram s) {
    spec_ = std::move(s);
    mask_.assign(spec_.data.size(), 1.0f);
    committed_ = mask_;
    undo_.clear();
    redo_.clear();
    float peak = 1e-9f;
    for (const auto& c : spec_.data) peak = std::max(peak, std::abs(c));
    floorDb_ = 20 * std::log10(peak) - rangeDb_;
    image_ = QImage(spec_.frames, spec_.bins, QImage::Format_RGB32);
    buildRows();
    renderColumns(0, spec_.frames - 1);
    setZoom(zoom_);
}

void SpectrogramView::setDepthDb(int db) { floorGain_ = float(std::pow(10.0, -db / 20.0)); }

void SpectrogramView::setLogScale(bool on) {
    logScale_ = on;
    if (image_.isNull()) return;
    buildRows();
    renderColumns(0, spec_.frames - 1);
    update();
}

void SpectrogramView::setZoom(double pxPerFrame) {
    zoom_ = std::clamp(pxPerFrame, 0.1, 64.0);
    const int w = std::max(1, int(std::ceil(spec_.frames * zoom_)));
    setMinimumWidth(w);
    setMaximumWidth(w);
    update();
}

// Log axis: log(1 + bin/kKnee), near-linear for the lowest bins so they do not eat the view.
static constexpr double kKnee = 6;

double SpectrogramView::posOfBin(double b) const {
    const double n = spec_.bins;
    return logScale_ ? std::log1p(std::max(0.0, b) / kKnee) / std::log1p(n / kKnee) : b / n;
}

double SpectrogramView::binOfPos(double p) const {
    const double n = spec_.bins;
    return logScale_ ? kKnee * std::expm1(p * std::log1p(n / kKnee)) : p * n;
}

int SpectrogramView::binAtY(double y) const {
    return std::clamp(int(binOfPos((height() - y) / height())), 0, spec_.bins - 1);
}

double SpectrogramView::yOfBin(double b) const { return height() - posOfBin(b) * height(); }

void SpectrogramView::buildRows() {
    rowLo_.resize(spec_.bins);
    rowHi_.resize(spec_.bins);
    for (int row = 0; row < spec_.bins; row++) {
        const int rb = spec_.bins - 1 - row;  // rows counted from the bottom
        const int lo = std::clamp(int(binOfPos(double(rb) / spec_.bins)), 0, spec_.bins - 1);
        rowLo_[row] = lo;
        rowHi_[row] = std::clamp(int(binOfPos(double(rb + 1) / spec_.bins)), lo + 1, spec_.bins);
    }
}

void SpectrogramView::renderColumns(int f0, int f1) {
    const auto& lut = colormap();
    for (int row = 0; row < spec_.bins; row++) {
        auto* line = reinterpret_cast<QRgb*>(image_.scanLine(row));
        for (int f = f0; f <= f1; f++) {
            // a row can cover several bins on the log axis: show the loudest so narrow tones stay visible
            float mag = 0;
            for (int b = rowLo_[row]; b < rowHi_[row]; b++) {
                const size_t i = size_t(f) * spec_.bins + b;
                mag = std::max(mag, std::abs(spec_.data[i]) * mask_[i]);
            }
            const float db = 20 * std::log10(mag + 1e-9f);
            line[f] = lut[std::clamp(int((db - floorDb_) / rangeDb_ * 255), 0, 255)];
        }
    }
}

void SpectrogramView::setPlayhead(int frame) {
    const int old = playhead_;
    playhead_ = frame;
    update(QRect(int(old * zoom_) - 2, 0, int(zoom_) + 4, height()));
    update(QRect(int(frame * zoom_) - 2, 0, int(zoom_) + 4, height()));
}

void SpectrogramView::paintEvent(QPaintEvent* e) {
    QPainter p(this);
    if (image_.isNull()) {
        p.fillRect(rect(), QColor(10, 10, 14));
        p.setPen(QColor(150, 150, 160));
        p.drawText(rect(), Qt::AlignCenter, tr("Open or drop an audio file (Ctrl+O)"));
        return;
    }
    const QRect r = e->rect();
    const double sy = double(spec_.bins) / height();
    p.drawImage(QRectF(r), image_, QRectF(r.x() / zoom_, r.y() * sy, r.width() / zoom_, r.height() * sy));
    p.setRenderHint(QPainter::Antialiasing);
    if (playhead_ >= 0) {
        p.setPen(QPen(QColor(120, 220, 255), 1.5));
        const double x = (playhead_ + 0.5) * zoom_;
        p.drawLine(QPointF(x, 0), QPointF(x, height()));
    }
    if (hover_ && !stroking_) {
        // preview exactly where a stroke would erase; with Shift, every harmonic too
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 170), 1));
        for (const Dab& d : dabs(hoverPos_, hoverShift_)) {
            if (d.halfBins == 0) {
                p.drawEllipse(d.c, radius_, radius_);
                continue;
            }
            const double top = yOfBin(d.bin + d.halfBins), bottom = yOfBin(d.bin - d.halfBins);
            p.drawEllipse(QRectF(d.c.x() - radius_, top, 2.0 * radius_, std::max(2.0, bottom - top)));
        }
    }
}

std::vector<SpectrogramView::Dab> SpectrogramView::dabs(QPointF c, bool harmonic) const {
    auto binAt = [&](double y) { return binOfPos((height() - y) / height()); };
    const double fundamental = binAt(c.y()) - 0.5;  // in bins from 0 Hz; bin b's center is b + 0.5
    if (!harmonic || fundamental < 0.5) return {{c}};
    // brush height at the fundamental, in bins; capped so neighbouring harmonics never merge
    const double span = binAt(c.y() - radius_) - binAt(c.y() + radius_);
    const double half = std::clamp(span / 2, 1.5, std::max(1.5, 0.45 * fundamental));
    std::vector<Dab> out;
    for (int k = 1; k <= harmonics_ && k * fundamental + 0.5 < spec_.bins; k++) {
        const double bin = k * fundamental + 0.5;
        out.push_back({{c.x(), yOfBin(bin)}, bin, half});
    }
    return out;
}

void SpectrogramView::stamp(const Dab& d) {
    const QPointF c = d.c;
    const double r = radius_;
    const int f0 = std::max(0, int(std::floor((c.x() - r) / zoom_)));
    const int f1 = std::min(spec_.frames - 1, int(std::floor((c.x() + r) / zoom_)));
    const bool inBins = d.halfBins > 0;
    const int b0 = inBins ? std::clamp(int(std::floor(d.bin - d.halfBins)), 0, spec_.bins - 1) : binAtY(c.y() + r);
    const int b1 = inBins ? std::clamp(int(std::floor(d.bin + d.halfBins)), 0, spec_.bins - 1) : binAtY(c.y() - r);
    if (f0 > f1) return;
    for (int f = f0; f <= f1; f++)
        for (int b = b0; b <= b1; b++) {
            // distance to the cell, not its center, so tiny brushes still hit the cell under them
            const double dx = spanDist(c.x(), f * zoom_, (f + 1) * zoom_) / r;
            const double dy = inBins ? spanDist(d.bin, b, b + 1) / d.halfBins
                                     : spanDist(c.y(), yOfBin(b + 1), yOfBin(b)) / r;
            const double dist = std::hypot(dx, dy);
            if (dist >= 1) continue;
            // full depth in the inner half, soft ramp to the edge so strokes do not click
            const float ramp = dist < 0.5 ? 0.0f : float((dist - 0.5) / 0.5);
            float& m = mask_[size_t(f) * spec_.bins + b];
            m = std::min(m, floorGain_ + (1 - floorGain_) * ramp);
        }
    strokeBox_ |= QRect(f0, b0, f1 - f0 + 1, b1 - b0 + 1);
    renderColumns(f0, f1);
    update(QRect(int(f0 * zoom_), 0, int((f1 - f0 + 1) * zoom_) + 2, height()));
}

void SpectrogramView::updateAround(QPointF p) {
    update(QRect(int(p.x()) - radius_ - 2, 0, 2 * radius_ + 4, height()));
}

void SpectrogramView::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || image_.isNull()) return;
    stroking_ = true;
    harmonic_ = e->modifiers() & Qt::ShiftModifier;
    strokeBox_ = QRect();
    last_ = e->position();
    updateAround(hoverPos_);
    for (const Dab& d : dabs(last_, harmonic_)) stamp(d);
}

void SpectrogramView::mouseMoveEvent(QMouseEvent* e) {
    if (image_.isNull()) return;
    const QPointF to = e->position();
    emit hovered(std::clamp(int(to.x() / zoom_), 0, spec_.frames - 1), binAtY(to.y()));
    updateAround(hoverPos_);
    hover_ = true;
    hoverShift_ = e->modifiers() & Qt::ShiftModifier;
    hoverPos_ = to;
    updateAround(to);
    if (!stroking_) return;
    // fill the gap between mouse events so fast strokes stay continuous
    const double dist = std::hypot(to.x() - last_.x(), to.y() - last_.y());
    const int steps = std::max(1, int(dist / std::max(1.0, radius_ / 3.0)));
    for (int i = 1; i <= steps; i++)
        for (const Dab& d : dabs(last_ + (to - last_) * (double(i) / steps), harmonic_)) stamp(d);
    last_ = to;
}

void SpectrogramView::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || !stroking_) return;
    stroking_ = false;
    if (strokeBox_.isEmpty()) return;
    const QRect& bx = strokeBox_;
    if (repair_) {
        repairToSurroundings(spec_, committed_, mask_, bx.left(), bx.right(), bx.top(), bx.bottom());
        renderColumns(bx.left(), bx.right());
        update();
    }
    UndoStep step{bx, {}};
    step.old.reserve(size_t(bx.width()) * bx.height());
    for (int f = bx.left(); f <= bx.right(); f++)
        for (int b = bx.top(); b <= bx.bottom(); b++) {
            const size_t i = size_t(f) * spec_.bins + b;
            step.old.push_back(committed_[i]);
            committed_[i] = mask_[i];
        }
    undo_.push_back(std::move(step));
    if (undo_.size() > 200) undo_.erase(undo_.begin());
    redo_.clear();
    emit edited();
}

// shortcut: zoom is not anchored at the cursor, add anchoring via the scroll area if it feels jumpy.
void SpectrogramView::wheelEvent(QWheelEvent* e) {
    if (!(e->modifiers() & Qt::ControlModifier) || image_.isNull()) return e->ignore();
    setZoom(zoom_ * std::pow(1.25, e->angleDelta().y() / 120.0));
    e->accept();
}

void SpectrogramView::leaveEvent(QEvent*) {
    hover_ = false;
    updateAround(hoverPos_);
}

// Exchanges the mask values in step.box with the ones stored in the step, so the same
// step undoes and then redoes.
void SpectrogramView::swapStep(UndoStep& step) {
    size_t k = 0;
    for (int f = step.box.left(); f <= step.box.right(); f++)
        for (int b = step.box.top(); b <= step.box.bottom(); b++) {
            const size_t i = size_t(f) * spec_.bins + b;
            std::swap(mask_[i], step.old[k++]);
            committed_[i] = mask_[i];
        }
    renderColumns(step.box.left(), step.box.right());
    update();
    emit edited();
}

bool SpectrogramView::undo() {
    if (undo_.empty() || stroking_) return false;
    redo_.push_back(std::move(undo_.back()));
    undo_.pop_back();
    swapStep(redo_.back());
    return true;
}

bool SpectrogramView::redo() {
    if (redo_.empty() || stroking_) return false;
    undo_.push_back(std::move(redo_.back()));
    redo_.pop_back();
    swapStep(undo_.back());
    return true;
}
