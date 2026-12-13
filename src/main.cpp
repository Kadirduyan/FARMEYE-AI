#include "ui/mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QSurfaceFormat>
#include <algorithm>
#include <opencv2/core.hpp>
#include <thread>

int main(int argc, char *argv[])
{
    // DNN çekirdeklerin en fazla yarısını (en çok 8) kullansın — arayüz akıcı kalsın
    cv::setNumThreads(std::clamp(static_cast<int>(std::thread::hardware_concurrency()) / 2, 2, 8));

    QSurfaceFormat fmt;
    fmt.setDepthBufferSize(24);
    fmt.setStencilBufferSize(8);
    fmt.setVersion(2, 1);
    fmt.setProfile(QSurfaceFormat::CompatibilityProfile);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("FarmEye AI"));
    app.setOrganizationName(QStringLiteral("FarmEye"));

    // SQLite eklentisi: build-ui/sqldrivers/qsqlite.dll
    QCoreApplication::addLibraryPath(QCoreApplication::applicationDirPath());
    QCoreApplication::addLibraryPath(QCoreApplication::applicationDirPath()
                                     + QStringLiteral("/sqldrivers"));
    QCoreApplication::addLibraryPath(QDir(QCoreApplication::applicationDirPath())
                                         .absoluteFilePath(QStringLiteral("plugins")));

    farmeye::MainWindow window;
    window.showMaximized();
    window.raise();
    window.activateWindow();
    return app.exec();
}
