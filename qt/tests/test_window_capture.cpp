#include "native_window.h"
#include "platform/win/window_capture.h"

#include <QCoreApplication>
#include <QImage>
#include <QString>
#include <QtTest/QtTest>

using bugshot::test::NativeWindow;
using bugshot::test::lastError;


class WindowCaptureTests : public QObject {
    Q_OBJECT

private slots:
    void enumeratesOnlyVisibleTitledWindows();
    void capturesTopLevelWindow();
    void rejectsDesktopMinimizedAndInvalidWindows();
};

void WindowCaptureTests::enumeratesOnlyVisibleTitledWindows()
{
    NativeWindow visible;
    QVERIFY2(visible.create(L"Bugshot capture test visible",
                 WS_OVERLAPPEDWINDOW, 320, 200, true),
        qPrintable(lastError()));

    NativeWindow hidden;
    QVERIFY2(hidden.create(L"Bugshot capture test hidden", WS_POPUP, 160,
                 120, false),
        qPrintable(lastError()));

    NativeWindow untitled;
    QVERIFY2(untitled.create(L"", WS_POPUP, 160, 120, true),
        qPrintable(lastError()));

    QCoreApplication::processEvents();

    const QList<bugshot::platform::TopLevelWindow> windows
        = bugshot::platform::enumerateTopLevelWindows();
    bool foundVisible = false;
    bool foundHidden = false;
    bool foundUntitled = false;
    for (const auto &window : windows) {
        if (window.handle == visible.handle()) {
            foundVisible = true;
        }
        if (window.handle == hidden.handle()) {
            foundHidden = true;
        }
        if (window.handle == untitled.handle()) {
            foundUntitled = true;
        }

        QVERIFY2(!window.title.trimmed().isEmpty(),
            "Enumerated window has an empty title.");
        QVERIFY2(window.physicalRect.width() > 0
                && window.physicalRect.height() > 0,
            "Enumerated window has an empty physical rectangle.");
    }

    QVERIFY2(foundVisible, "The visible titled window was not enumerated.");
    QVERIFY2(!foundHidden, "The hidden window was enumerated.");
    QVERIFY2(!foundUntitled, "The untitled window was enumerated.");
}

void WindowCaptureTests::capturesTopLevelWindow()
{
    NativeWindow window;
    QVERIFY2(window.create(L"Bugshot capture test window", WS_POPUP, 320,
                 200, true),
        qPrintable(lastError()));
    QCoreApplication::processEvents();

    const bugshot::platform::CaptureResult result
        = bugshot::platform::captureWindow(window.handle());
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY(!result.image.isNull());
    QCOMPARE(result.image.format(), QImage::Format_RGB32);
    QCOMPARE(result.image.size(), result.physicalRect.size());
    QVERIFY(result.physicalRect.width() > 0);
    QVERIFY(result.physicalRect.height() > 0);

    // The test window fills its client area with RGB(32, 96, 128); the
    // captured centre must contain that paint, not an empty bitmap.
    const QRgb centre = result.image.pixel(result.image.width() / 2,
        result.image.height() / 2);
    QCOMPARE(qRed(centre), 32);
    QCOMPARE(qGreen(centre), 96);
    QCOMPARE(qBlue(centre), 128);
}

void WindowCaptureTests::rejectsDesktopMinimizedAndInvalidWindows()
{
    const bugshot::platform::CaptureResult desktop
        = bugshot::platform::captureWindow(GetDesktopWindow());
    QVERIFY(!desktop.ok);
    QVERIFY2(desktop.error.contains(QStringLiteral("desktop"),
                 Qt::CaseInsensitive),
        qPrintable(desktop.error));

    const bugshot::platform::CaptureResult invalid
        = bugshot::platform::captureWindow(nullptr);
    QVERIFY(!invalid.ok);

    NativeWindow minimized;
    QVERIFY2(minimized.create(L"Bugshot capture test minimized",
                 WS_OVERLAPPEDWINDOW, 320, 200, true),
        qPrintable(lastError()));
    ShowWindow(minimized.handle(), SW_MINIMIZE);
    QCoreApplication::processEvents();
    QVERIFY2(IsIconic(minimized.handle()),
        "The test window did not enter the minimized state.");

    const bugshot::platform::CaptureResult minimizedResult
        = bugshot::platform::captureWindow(minimized.handle());
    QVERIFY(!minimizedResult.ok);
    QVERIFY2(minimizedResult.error.contains(QStringLiteral("minimized"),
                 Qt::CaseInsensitive),
        qPrintable(minimizedResult.error));

    NativeWindow zeroArea;
    QVERIFY2(zeroArea.create(L"Bugshot capture test zero area", WS_POPUP,
                 1, 1, true),
        qPrintable(lastError()));
    SetWindowPos(zeroArea.handle(), nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    QCoreApplication::processEvents();
    const bugshot::platform::CaptureResult zeroResult
        = bugshot::platform::captureWindow(zeroArea.handle());
    QVERIFY(!zeroResult.ok);
    QVERIFY2(zeroResult.error.contains(QStringLiteral("zero-area"),
                 Qt::CaseInsensitive),
        qPrintable(zeroResult.error));
}

int runWindowCaptureTests(int argc, char **argv)
{
    WindowCaptureTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "test_window_capture.moc"
