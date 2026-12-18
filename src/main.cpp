#include "audio.h"
#include "spectrogram_view.h"
#include "stft.h"

#include <QAction>
#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>

class MainWindow : public QMainWindow {
public:
    MainWindow() {
        view_ = new SpectrogramView;
        scroll_ = new QScrollArea;
        scroll_->setWidget(view_);
        scroll_->setWidgetResizable(true);
        setCentralWidget(scroll_);
        resize(1200, 700);
        setWindowTitle("specpaint");

        auto* file = menuBar()->addMenu(tr("&File"));
        file->addAction(tr("&Open..."), QKeySequence::Open, this, &MainWindow::open);
        saveAct_ = file->addAction(tr("&Save As WAV..."), QKeySequence::Save, this, &MainWindow::save);
        file->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);
        auto* edit = menuBar()->addMenu(tr("&Edit"));
        edit->addAction(tr("&Undo stroke"), QKeySequence::Undo, view_, &SpectrogramView::undo);

        auto* tb = addToolBar(tr("Tools"));
        playAct_ = tb->addAction(tr("Play / Stop"), this, &MainWindow::togglePlay);
        playAct_->setShortcut(Qt::Key_Space);
        playAct_->setToolTip(tr("Play the edited audio from the left edge of the view (Space)"));
        tb->addSeparator();
        tb->addWidget(new QLabel(tr(" Brush ")));
        auto* brush = new QSpinBox;
        brush->setRange(2, 100);
        brush->setValue(12);
        brush->setSuffix(" px");
        brush->setAccessibleName(tr("Brush radius"));
        connect(brush, &QSpinBox::valueChanged, view_, &SpectrogramView::setBrushRadius);
        tb->addWidget(brush);
        saveAct_->setEnabled(false);
        playAct_->setEnabled(false);

        connect(view_, &SpectrogramView::edited, this, [this] { stale_ = true; });
        connect(view_, &SpectrogramView::hovered, this, [this](int f, int b) {
            const auto& s = view_->spectrogram();
            statusBar()->showMessage(QString("%1 s   %2 Hz   (drag to erase, Ctrl+Z undo)")
                                         .arg(double(f) * s.hop / rate_, 0, 'f', 3)
                                         .arg(double(b) * rate_ / s.n, 0, 'f', 0));
        });
        connect(&timer_, &QTimer::timeout, this, [this] {
            if (!player_.playing()) {
                timer_.stop();
                view_->setPlayhead(-1);
                return;
            }
            view_->setPlayhead(int(player_.position() / view_->spectrogram().hop));
        });
    }

private:
    void open() {
        const QString path = QFileDialog::getOpenFileName(this, tr("Open audio"), {}, tr("Audio (*.wav *.flac *.mp3);;All files (*)"));
        if (path.isEmpty()) return;
        std::vector<float> pcm;
        unsigned rate = 0;
        std::string err;
        if (!loadMono(path.toStdString(), pcm, rate, err)) {
            QMessageBox::warning(this, tr("Open failed"), QString::fromStdString(err));
            return;
        }
        player_.stop();
        pcm_ = std::move(pcm);
        rate_ = rate;
        path_ = path;
        view_->setSpectrogram(stft(pcm_));
        stale_ = true;
        saveAct_->setEnabled(true);
        playAct_->setEnabled(true);
        setWindowTitle(QFileInfo(path).fileName() + " - specpaint");
    }

    // shortcut: full resynthesis on the UI thread (~1 s for a few minutes of audio); resynth only dirty frames if it lags.
    const std::vector<float>& synth() {
        if (stale_) {
            out_ = istft(view_->spectrogram(), view_->mask(), pcm_.size());
            stale_ = false;
        }
        return out_;
    }

    void togglePlay() {
        if (player_.playing()) {
            player_.stop();
            return;
        }
        const size_t start = size_t(scroll_->horizontalScrollBar()->value()) * view_->spectrogram().hop;
        if (!player_.play(synth(), rate_, start)) {
            QMessageBox::warning(this, tr("Playback failed"), tr("Could not open the audio device."));
            return;
        }
        timer_.start(30);
    }

    void save() {
        const QFileInfo fi(path_);
        const QString def = fi.dir().filePath(fi.completeBaseName() + "-edited.wav");
        const QString path = QFileDialog::getSaveFileName(this, tr("Save edited audio"), def, tr("WAV (*.wav)"));
        if (path.isEmpty()) return;
        if (!saveWav(path.toStdString(), synth(), rate_))
            QMessageBox::warning(this, tr("Save failed"), tr("Could not write %1").arg(path));
        else
            statusBar()->showMessage(tr("Saved %1").arg(path), 5000);
    }

    SpectrogramView* view_;
    QScrollArea* scroll_;
    QAction *saveAct_, *playAct_;
    QTimer timer_;
    Player player_;
    std::vector<float> pcm_, out_;
    unsigned rate_ = 44100;
    bool stale_ = true;
    QString path_;
};

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    MainWindow w;
    w.show();
    return app.exec();
}
