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
#include "ui/icons.h"
#include "ui/main_window.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointF>
#include <QRegularExpression>
#include <QStandardPaths>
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

namespace {

QString instanceServerName()
{
    const QString location = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QByteArray digest = QCryptographicHash::hash(location.toUtf8(), QCryptographicHash::Sha256);
    return QStringLiteral("bugshot-qt-") + QString::fromLatin1(digest.toHex().left(16));
}

bool notifyRunningInstance(const QString &name)
{
    QLocalSocket socket;
    socket.connectToServer(name);
    if (!socket.waitForConnected(500))
        return false;
    socket.write("show\n");
    socket.flush();
    socket.waitForBytesWritten(500);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState)
        socket.waitForDisconnected(500);
    return true;
}

} // namespace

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

    // The four DNDL roles resolve their own families from the token table; there is
    // no product font resource to register any more.
    QApplication::setFont(bugshot::ui::dndl::sansFont(
        bugshot::ui::dndl::fontSize("--d3-fs-base", 0)));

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
    QCommandLineOption noTrayOption(
        QStringLiteral("no-tray"),
        QStringLiteral("Do not create a system tray icon; closing the window exits."));
    QCommandLineOption viewOption(
        QStringLiteral("view"),
        QStringLiteral("Set the canvas view for UI review: fit or a percentage from 10 to 800."),
        QStringLiteral("zoom"));
    QCommandLineOption panOption(
        QStringLiteral("pan"),
        QStringLiteral("Pan the canvas by X,Y widget pixels after the view is applied."),
        QStringLiteral("X,Y"));
    QCommandLineOption libraryOption(
        QStringLiteral("library"),
        QStringLiteral("Open the saved-session library after startup, for UI review."));
    QCommandLineOption themeOption(
        QStringLiteral("theme"),
        QStringLiteral("Set the DNDL theme: paper (default) or terminal."),
        QStringLiteral("name"));
    parser.addOption(demoOption);
    parser.addOption(screenshotOption);
    parser.addOption(sizeOption);
    parser.addOption(noTrayOption);
    parser.addOption(viewOption);
    parser.addOption(panOption);
    parser.addOption(libraryOption);
    parser.addOption(themeOption);
    parser.process(application);

    if (parser.isSet(themeOption)) {
        const QString name = parser.value(themeOption).trimmed().toLower();
        if (name == QStringLiteral("terminal")) {
            bugshot::ui::dndl::setTheme(bugshot::ui::dndl::Theme::Terminal);
        } else if (name == QStringLiteral("paper")) {
            bugshot::ui::dndl::setTheme(bugshot::ui::dndl::Theme::Paper);
        } else {
            qWarning("--theme expects paper or terminal.");
            return 2;
        }
        QApplication::setFont(bugshot::ui::dndl::sansFont(
            bugshot::ui::dndl::fontSize("--d3-fs-base", 0)));
    }

    QApplication::setWindowIcon(bugshot::ui::applicationIcon());

    const bool screenshot = parser.isSet(screenshotOption);
    const bool trayEnabled = !screenshot && !parser.isSet(noTrayOption);
    const QString instanceName = instanceServerName();
    // The screenshot path must be independent: a running desktop instance must not
    // swallow a headless render or keep the render alive through its tray.
    if (trayEnabled && notifyRunningInstance(instanceName))
        return 0;

    bugshot::MainWindow window(nullptr, trayEnabled);
    QObject::connect(&window, &bugshot::MainWindow::quitRequested, &application,
                     [] { QApplication::quit(); });

    QLocalServer instanceServer;
    if (trayEnabled) {
        QLocalServer::removeServer(instanceName);
        if (instanceServer.listen(instanceName)) {
            QObject::connect(&instanceServer, &QLocalServer::newConnection, &window,
                             [&instanceServer, &window] {
                while (QLocalSocket *socket = instanceServer.nextPendingConnection()) {
                    socket->setReadBufferSize(64);
                    QObject::connect(socket, &QLocalSocket::readyRead, socket,
                                     [socket, &window] {
                        const QByteArray data = socket->readAll();
                        if (!data.contains('\n') && data.size() < 64)
                            return;
                        if (data.trimmed() == "show")
                            window.showFromTray();
                        socket->disconnectFromServer();
                    });
                    QObject::connect(socket, &QLocalSocket::disconnected,
                                     socket, &QLocalSocket::deleteLater);
                }
            });
        } else if (notifyRunningInstance(instanceName)) {
            return 0;
        } else {
            qWarning("Could not listen for a second instance; starting without it.");
        }
    }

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

    qreal viewPercent = -1.0;
    if (parser.isSet(viewOption)) {
        const QString value = parser.value(viewOption).trimmed().toLower();
        if (value == QStringLiteral("fit")) {
            viewPercent = 0.0;
        } else {
            static const QRegularExpression percentPattern(
                QStringLiteral("^(\\d{1,3}(?:\\.\\d+)?)%?$"));
            const QRegularExpressionMatch match = percentPattern.match(value);
            const qreal percent = match.hasMatch() ? match.captured(1).toDouble() : -1.0;
            if (percent < 10.0 || percent > 800.0) {
                qWarning("--view expects fit or a percentage from 10 to 800.");
                return 2;
            }
            viewPercent = percent;
        }
    }

    QPointF viewPan;
    if (parser.isSet(panOption)) {
        static const QRegularExpression panPattern(
            QStringLiteral("^(-?\\d+(?:\\.\\d+)?),(-?\\d+(?:\\.\\d+)?)$"));
        const QRegularExpressionMatch match = panPattern.match(parser.value(panOption).trimmed());
        if (!match.hasMatch()) {
            qWarning("--pan expects X,Y in widget pixels.");
            return 2;
        }
        viewPan = QPointF(match.captured(1).toDouble(), match.captured(2).toDouble());
    }

    if (parser.isSet(demoOption))
        window.loadDemoDocument();
    window.show();

    if (parser.isSet(libraryOption)) {
        QTimer::singleShot(60, &window, [&window] { window.showSessionLibrary(); });
    }

    if (viewPercent >= 0.0 || !viewPan.isNull()) {
        // The canvas gets its final size from the show/layout pass, so the view is
        // applied one event-loop turn later; screenshot capture waits long enough.
        QTimer::singleShot(50, &window, [&window, viewPercent, viewPan] {
            window.setInitialView(viewPercent, viewPan);
        });
    }

    if (screenshot) {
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
