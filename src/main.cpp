#include "mainwindow.h"

#include <QApplication>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("specpaint");
    MainWindow w;
    w.show();
    if (argc > 1) w.loadFile(QString::fromLocal8Bit(argv[1]));
    return app.exec();
}
