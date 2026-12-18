#pragma once
#include "audio.h"

#include <QMainWindow>
#include <QTimer>

class QAction;
class QScrollArea;
class SpectrogramView;

class MainWindow : public QMainWindow {
public:
    MainWindow();
    bool loadFile(const QString& path);

protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    void open();
    void save();
    void togglePlay();
    bool startPlayback(size_t startSample);
    const std::vector<float>& synth();

    SpectrogramView* view_;
    QScrollArea* scroll_;
    QAction *saveAct_, *playAct_, *abAct_;
    QTimer timer_;
    Player player_;
    std::vector<float> pcm_, out_;
    unsigned rate_ = 44100;
    bool stale_ = true;
    QString path_;
};
