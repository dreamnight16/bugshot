#if defined(_WIN32)
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#endif

#include "infra/session_store.h"
#include "ui/dndl_style.h"
#include "ui/main_window.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QStyleFactory>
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
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setApplicationName(QString::fromLatin1(bugshot::infra::kApplicationName));
    QApplication::setApplicationDisplayName(QStringLiteral("Bugshot"));
    QApplication::setOrganizationName(QStringLiteral("DreamNight"));
    QApplication::setApplicationVersion(QStringLiteral(BUGSHOT_VERSION));

    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/DelaGothicOne.ttf"));
    QApplication::setFont(bugshot::ui::dndl::uiFont(13));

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
    QCommandLineOption sizeOption(
        QStringLiteral("size"),
        QStringLiteral("Set the window size for UI review, for example 1280x820."),
        QStringLiteral("WxH"));
    parser.addOption(demoOption);
    parser.addOption(screenshotOption);
    parser.addOption(sizeOption);
    parser.process(application);

    bugshot::MainWindow window;
    if (parser.isSet(sizeOption)) {
        static const QRegularExpression sizePattern(
            QStringLiteral("^(\\d{3,5})x(\\d{3,5})$"), QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch match = sizePattern.match(parser.value(sizeOption).trimmed());
        if (!match.hasMatch()) {
            qWarning("--size expects WxH with three to five digits per side.");
            return 2;
        }
        window.resize(qBound(980, match.captured(1).toInt(), 7680),
                      qBound(640, match.captured(2).toInt(), 4320));
    }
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
