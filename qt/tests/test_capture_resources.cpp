#include "native_window.h"
#include "platform/win/screen_capture.h"
#include "platform/win/window_capture.h"

#include <QImage>
#include <QtTest/QtTest>

#include <windows.h>

namespace {

// Warmup absorbs one-time caches in the Windows GDI and Qt paint paths. The
// measured loop then leaks one handle per iteration if capture cleanup regresses.
constexpr int kWarmupIterations = 6;
constexpr int kMeasuredIterations = 80;
constexpr LONG kMaxGdiGrowth = 8;
constexpr LONG kMaxUserGrowth = 8;

LONG guiObjects(DWORD kind)
{
    return GetGuiResources(GetCurrentProcess(), kind);
}

QString growthMessage(const char *label, LONG before, LONG after, LONG limit)
{
    return QStringLiteral("%1 grew from %2 to %3 (limit +%4) over %5 measured iterations.")
        .arg(QLatin1String(label))
        .arg(before)
        .arg(after)
        .arg(limit)
        .arg(kMeasuredIterations);
}

} // namespace

class CaptureResourceTests : public QObject {
    Q_OBJECT

private slots:
    void desktopAndRegionCaptureKeepGuiResourcesBounded();
    void windowCaptureKeepsGuiResourcesBounded();
};

void CaptureResourceTests::desktopAndRegionCaptureKeepGuiResourcesBounded()
{
    bugshot::platform::DesktopFrame probe = bugshot::platform::captureDesktop();
    if (!probe.ok())
        QSKIP(qPrintable(probe.error));

    for (int i = 0; i < kWarmupIterations; ++i) {
        const bugshot::platform::DesktopFrame frame = bugshot::platform::captureDesktop();
        QVERIFY2(frame.ok(), qPrintable(frame.error));
        QCOMPARE(frame.image.size(), frame.physical.size());
    }

    const LONG gdiBefore = guiObjects(GR_GDIOBJECTS);
    const LONG userBefore = guiObjects(GR_USEROBJECTS);
    for (int i = 0; i < kMeasuredIterations; ++i) {
        const bugshot::platform::DesktopFrame frame = bugshot::platform::captureDesktop();
        QVERIFY2(frame.ok(), qPrintable(frame.error));
        QVERIFY(!frame.image.isNull());
        QCOMPARE(frame.image.size(), frame.physical.size());

        const QRect region(frame.physical.width() / 4, frame.physical.height() / 4,
                           frame.physical.width() / 2, frame.physical.height() / 2);
        const QImage cropped = frame.image.copy(region);
        QVERIFY2(!cropped.isNull(), qPrintable(QStringLiteral("iteration %1").arg(i)));
        QCOMPARE(cropped.size(), region.size());
    }
    const LONG gdiAfter = guiObjects(GR_GDIOBJECTS);
    const LONG userAfter = guiObjects(GR_USEROBJECTS);

    qInfo("desktop/region stress: iterations=%d warmup=%d gdi=%ld->%ld user=%ld->%ld",
          kMeasuredIterations, kWarmupIterations, gdiBefore, gdiAfter, userBefore, userAfter);
    QVERIFY2(gdiAfter - gdiBefore <= kMaxGdiGrowth,
             qPrintable(growthMessage("GDI objects", gdiBefore, gdiAfter, kMaxGdiGrowth)));
    QVERIFY2(userAfter - userBefore <= kMaxUserGrowth,
             qPrintable(growthMessage("USER objects", userBefore, userAfter, kMaxUserGrowth)));
}

void CaptureResourceTests::windowCaptureKeepsGuiResourcesBounded()
{
    bugshot::test::NativeWindow window;
    if (!window.create(L"Bugshot capture resource test", WS_POPUP, 320, 200, true))
        QSKIP(qPrintable(bugshot::test::lastError()));
    QCoreApplication::processEvents();

    for (int i = 0; i < kWarmupIterations; ++i) {
        const bugshot::platform::CaptureResult result
            = bugshot::platform::captureWindow(window.handle());
        QVERIFY2(result.ok, qPrintable(result.error));
    }

    const LONG gdiBefore = guiObjects(GR_GDIOBJECTS);
    const LONG userBefore = guiObjects(GR_USEROBJECTS);
    for (int i = 0; i < kMeasuredIterations; ++i) {
        const bugshot::platform::CaptureResult result
            = bugshot::platform::captureWindow(window.handle());
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(!result.image.isNull());
        QCOMPARE(result.image.size(), result.physicalRect.size());
        QVERIFY2(result.physicalRect.width() > 0 && result.physicalRect.height() > 0,
                 qPrintable(QStringLiteral("iteration %1").arg(i)));
    }
    const LONG gdiAfter = guiObjects(GR_GDIOBJECTS);
    const LONG userAfter = guiObjects(GR_USEROBJECTS);

    qInfo("window stress: iterations=%d warmup=%d gdi=%ld->%ld user=%ld->%ld",
          kMeasuredIterations, kWarmupIterations, gdiBefore, gdiAfter, userBefore, userAfter);
    QVERIFY2(gdiAfter - gdiBefore <= kMaxGdiGrowth,
             qPrintable(growthMessage("GDI objects", gdiBefore, gdiAfter, kMaxGdiGrowth)));
    QVERIFY2(userAfter - userBefore <= kMaxUserGrowth,
             qPrintable(growthMessage("USER objects", userBefore, userAfter, kMaxUserGrowth)));
}

int runCaptureResourceTests(int argc, char **argv)
{
    CaptureResourceTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "test_capture_resources.moc"
