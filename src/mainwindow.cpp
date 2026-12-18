#include "mainwindow.h"

#include "spectrogram_view.h"
#include "stft.h"

#include <QAction>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <algorithm>

static const char* kHint = "Drag: erase   R: repair mode   Shift+drag: with harmonics   Ctrl+wheel: zoom   Space: play   B: A/B original";

MainWindow::MainWindow() {
    QFile qss(":/style.qss");
    if (qss.open(QIODevice::ReadOnly)) setStyleSheet(QString::fromUtf8(qss.readAll()));

    view_ = new SpectrogramView;
    scroll_ = new QScrollArea;
    scroll_->setWidget(view_);
    scroll_->setWidgetResizable(true);
    scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setFrameShape(QFrame::NoFrame);
    setCentralWidget(scroll_);
    setAcceptDrops(true);
    resize(1200, 700);
    setWindowTitle("specpaint");

    auto* file = menuBar()->addMenu(tr("&File"));
    file->addAction(tr("&Open..."), QKeySequence::Open, this, &MainWindow::open);
    saveAct_ = file->addAction(tr("&Save As WAV..."), QKeySequence::Save, this, &MainWindow::save);
    file->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);
    auto* edit = menuBar()->addMenu(tr("&Edit"));
    edit->addAction(tr("&Undo stroke"), QKeySequence::Undo, view_, &SpectrogramView::undo);
    edit->addAction(tr("&Redo stroke"), QKeySequence::Redo, view_, &SpectrogramView::redo);

    auto* tb = addToolBar(tr("Tools"));
    tb->setMovable(false);
    playAct_ = tb->addAction(tr("Play"), this, &MainWindow::togglePlay);
    playAct_->setShortcut(Qt::Key_Space);
    playAct_->setToolTip(tr("Play or stop from the left edge of the view (Space)"));
    abAct_ = tb->addAction(tr("A/B: original"));
    abAct_->setCheckable(true);
    abAct_->setShortcut(Qt::Key_B);
    abAct_->setToolTip(tr("Hear the unedited audio; switches live during playback (B)"));
    connect(abAct_, &QAction::toggled, this, [this](bool original) {
        statusBar()->showMessage(original ? tr("Hearing the original") : tr("Hearing the edit"), 2000);
        if (player_.playing()) startPlayback(player_.position());
    });
    tb->addSeparator();
    auto* repairAct = tb->addAction(tr("Repair"));
    repairAct->setCheckable(true);
    repairAct->setShortcut(Qt::Key_R);
    repairAct->setToolTip(tr("Strokes pull sounds down to the level around them instead of erasing, so no silent hole is left (R)"));
    connect(repairAct, &QAction::toggled, view_, &SpectrogramView::setRepairMode);
    auto* logAct = tb->addAction(tr("Log frequency"));
    logAct->setCheckable(true);
    logAct->setChecked(true);
    logAct->setShortcut(Qt::Key_L);
    logAct->setToolTip(tr("Octaves get equal height, so hum and voices are not squashed at the bottom (L)"));
    connect(logAct, &QAction::toggled, view_, &SpectrogramView::setLogScale);
    tb->addSeparator();

    auto addSpin = [&](const QString& label, const char* name, int lo, int hi, int value, const QString& suffix) {
        tb->addWidget(new QLabel(label));
        auto* s = new QSpinBox;
        s->setObjectName(name);
        s->setRange(lo, hi);
        s->setValue(value);
        s->setSuffix(suffix);
        s->setAccessibleName(label);
        tb->addWidget(s);
        return s;
    };
    auto* brush = addSpin(tr("Brush"), "brush", 2, 100, 12, " px");
    connect(brush, &QSpinBox::valueChanged, view_, &SpectrogramView::setBrushRadius);
    auto* depth = addSpin(tr("Depth"), "depth", 3, 120, 120, " dB");
    depth->setToolTip(tr("How much a stroke attenuates: 120 dB erases, 6-20 dB tames"));
    connect(depth, &QSpinBox::valueChanged, view_, &SpectrogramView::setDepthDb);
    view_->setDepthDb(depth->value());
    auto* harm = addSpin(tr("Harmonics"), "harmonics", 2, 40, 10, "");
    harm->setToolTip(tr("How many harmonics Shift+drag erases (mains hum: 10-20)"));
    connect(harm, &QSpinBox::valueChanged, view_, &SpectrogramView::setHarmonics);

    saveAct_->setEnabled(false);
    playAct_->setEnabled(false);
    statusBar()->showMessage(tr(kHint));

    connect(view_, &SpectrogramView::edited, this, [this] { stale_ = true; });
    connect(view_, &SpectrogramView::hovered, this, [this](int f, int b) {
        const auto& s = view_->spectrogram();
        statusBar()->showMessage(QString("%1 s   %2 Hz      %3")
                                     .arg(double(f) * s.hop / rate_, 0, 'f', 3)
                                     .arg(double(b) * rate_ / s.n, 0, 'f', 0)
                                     .arg(tr(kHint)));
    });
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (!player_.playing()) {
            timer_.stop();
            playAct_->setText(tr("Play"));
            view_->setPlayhead(-1);
            return;
        }
        view_->setPlayhead(int(player_.position() / view_->spectrogram().hop));
    });
}

bool MainWindow::loadFile(const QString& path) {
    Channels pcm;
    unsigned rate = 0;
    std::string err;
    if (!loadAudio(path.toStdString(), pcm, rate, err)) {
        QMessageBox::warning(this, tr("Open failed"), tr("%1: %2").arg(path, QString::fromStdString(err)));
        return false;
    }
    player_.stop();
    pcm_ = std::move(pcm);
    rate_ = rate;
    path_ = path;
    specs_.clear();
    if (pcm_.size() == 1) {
        view_->setSpectrogram(stft(pcm_[0]));
    } else {
        // shortcut: keeps one STFT per channel plus a display mix (~130 MB per channel-minute at 44.1 kHz); stream if files get long.
        std::vector<float> mix(pcm_[0].size(), 0.0f);
        for (const auto& c : pcm_) {
            specs_.push_back(stft(c));
            for (size_t i = 0; i < mix.size(); i++) mix[i] += c[i] / float(pcm_.size());
        }
        view_->setSpectrogram(stft(mix));
    }
    // short clips fill the window instead of being a thin strip
    view_->setZoom(std::max(1.0, scroll_->viewport()->width() / double(view_->spectrogram().frames)));
    stale_ = true;
    saveAct_->setEnabled(true);
    playAct_->setEnabled(true);
    setWindowTitle(QString("%1 (%2 ch, %3 Hz) - specpaint").arg(QFileInfo(path).fileName()).arg(pcm_.size()).arg(rate_));
    return true;
}

void MainWindow::open() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Open audio"), {}, tr("Audio (*.wav *.flac *.mp3);;All files (*)"));
    if (!path.isEmpty()) loadFile(path);
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* e) {
    const auto urls = e->mimeData()->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile()) loadFile(urls.first().toLocalFile());
}

// shortcut: full resynthesis on the UI thread (~1 s per channel for a few minutes of audio); resynth only dirty frames if it lags.
const Channels& MainWindow::synth() {
    if (stale_) {
        out_.resize(pcm_.size());
        for (size_t c = 0; c < pcm_.size(); c++)
            out_[c] = istft(specs_.empty() ? view_->spectrogram() : specs_[c], view_->mask(), pcm_[c].size());
        stale_ = false;
    }
    return out_;
}

bool MainWindow::exportWav(const QString& path) { return saveWav(path.toStdString(), synth(), rate_); }

bool MainWindow::startPlayback(size_t startSample) {
    if (!player_.play(abAct_->isChecked() ? pcm_ : synth(), rate_, startSample)) {
        QMessageBox::warning(this, tr("Playback failed"), tr("Could not open the audio device."));
        return false;
    }
    playAct_->setText(tr("Stop"));
    timer_.start(30);
    return true;
}

void MainWindow::togglePlay() {
    if (player_.playing()) {
        player_.stop();
        return;
    }
    const double frame = scroll_->horizontalScrollBar()->value() / view_->zoom();
    startPlayback(size_t(frame * view_->spectrogram().hop));
}

void MainWindow::save() {
    const QFileInfo fi(path_);
    const QString def = fi.dir().filePath(fi.completeBaseName() + "-edited.wav");
    const QString path = QFileDialog::getSaveFileName(this, tr("Save edited audio"), def, tr("WAV (*.wav)"));
    if (path.isEmpty()) return;
    if (!exportWav(path))
        QMessageBox::warning(this, tr("Save failed"), tr("Could not write %1").arg(path));
    else
        statusBar()->showMessage(tr("Saved %1").arg(path), 5000);
}
