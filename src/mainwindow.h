#pragma once
#include "audio.h"
#include "stft.h"

#include <QMainWindow>
#include <QTimer>

class QAction;
class QScrollArea;
class SpectrogramView;

class MainWindow : public QMainWindow {
public:
    MainWindow();
    bool loadFile(const QString& path);
    bool exportWav(const QString& path);  // the edited audio, every channel

protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    void open();
    void save();
    void togglePlay();
    bool startPlayback(size_t startSample);
    const Channels& synth();

    SpectrogramView* view_;
    QScrollArea* scroll_;
    QAction *saveAct_, *playAct_, *abAct_;
    QTimer timer_;
    Player player_;
    Channels pcm_, out_;
    std::vector<Spectrogram> specs_;  // per channel when there is more than one; mono uses the view's
    unsigned rate_ = 44100;
    bool stale_ = true;
    QString path_;
};
