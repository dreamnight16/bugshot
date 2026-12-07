#if defined(_WIN32)
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#endif

#include "infra/session_store.h"
#include "ui/main_window.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QTimer>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif
#endif

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
#endif

    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication application(argc, argv);
    QApplication::setApplicationName(QString::fromLatin1(bugshot::infra::kApplicationName));
    QApplication::setApplicationDisplayName(QStringLiteral("Bugshot"));
    QApplication::setOrganizationName(QStringLiteral("DreamNight"));
    QApplication::setApplicationVersion(QStringLiteral(BUGSHOT_VERSION));

    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/DelaGothicOne.ttf"));
    QFont interfaceFont(QStringLiteral("M PLUS Rounded 1c"));
    interfaceFont.setStyleHint(QFont::SansSerif);
    interfaceFont.setPixelSize(13);
    QApplication::setFont(interfaceFont);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Native screen capture and bug-report tool."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption demoOption(QStringLiteral("demo"),
                                  QStringLiteral("Load a synthetic capture for UI review."));
    QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"),
        QStringLiteral("Save a window screenshot after startup and quit."),
        QStringLiteral("path"));
    parser.addOption(demoOption);
    parser.addOption(screenshotOption);
    parser.process(application);

    bugshot::MainWindow window;
    if (parser.isSet(demoOption))
        window.loadDemoDocument();
    window.show();

    if (parser.isSet(screenshotOption)) {
        const QString path = parser.value(screenshotOption);
        QTimer::singleShot(1200, &window, [&window, path] {
            const QFileInfo info(path);
            QDir().mkpath(info.absolutePath());
            window.grab().save(path, "PNG");
            QApplication::quit();
        });
    }

    return application.exec();
}
