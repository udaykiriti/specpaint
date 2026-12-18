#include "mainwindow.h"

#include <QApplication>
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--version") || !std::strcmp(argv[i], "-V")) {
            std::puts("specpaint " SPECPAINT_VERSION);
            return 0;
        }
        if (!std::strcmp(argv[i], "--help") || !std::strcmp(argv[i], "-h")) {
            std::puts("usage: specpaint [FILE] [--version]\n"
                      "Spectral audio editor: paint on the spectrogram to erase or repair sounds.");
            return 0;
        }
    }
    QApplication app(argc, argv);
    app.setApplicationName("specpaint");
    app.setApplicationVersion(SPECPAINT_VERSION);
    app.setDesktopFileName("specpaint");
    MainWindow w;
    w.show();
    if (argc > 1) w.loadFile(QString::fromLocal8Bit(argv[1]));
    return app.exec();
}
