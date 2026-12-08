#include "core/annotation_renderer.h"
#include "core/annotation.h"
#include "core/commands.h"
#include "core/document.h"
#include "core/geometry.h"
#include "infra/session_store.h"
#include "ui/canvas_widget.h"
#include "ui/capture_overlay.h"
#include "ui/dndl_style.h"
#include "ui/icons.h"
#include "ui/main_window.h"
#include "ui/session_library.h"
#include "ui/uia_probe_runner.h"
#ifdef Q_OS_WIN
#include "platform/win/screen_capture.h"
#include "platform/win/uia_probe.h"
#include "ui/window_capture_runner.h"
#endif

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineF>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QThread>
#include <QToolButton>
#include <QUndoStack>
#include <QtTest/QtTest>

#include <atomic>
#include <cmath>

using namespace bugshot;

namespace {

QImage blankImage(const QSize &size, const QColor &color = QColor(QStringLiteral("#F6EEDB")))
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(color);
    return image;
}

qreal linearChannel(qreal value)
{
    return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

qreal relativeLuminance(const QColor &color)
{
    return 0.2126 * linearChannel(color.redF())
         + 0.7152 * linearChannel(color.greenF())
         + 0.0722 * linearChannel(color.blueF());
}

} // namespace

class BugshotTests : public QObject {
    Q_OBJECT

private slots:
    void geometryMapsDipsToPixels();
    void viewportRoundTrip();
    void documentHitTesting();
    void commandsUndoRedo();
    void redactionIsOpaque();
    void sessionRoundTrip();
    void uiaSnapshotRoundTrip();
    void uiaProbeReturnsTreeOrError();
    void sessionRejectsTamperedHash();
    void sessionRejectsEscapingImage();
    void bundleWritesAllArtifacts();
    void asyncProbeRunsOffTheGuiThread();
#ifdef Q_OS_WIN
    void asyncWindowCaptureRunsOffTheGuiThread();
#endif
    void sessionPreservesCreatedAt();
    void desktopCaptureProducesFrame();
    void regionOverlayCropsPhysicalPixels();
    void dndlTokensDriveTheInterface();
    void dndlTextPairsMeetContrast();
    void dndlFocusRingMeetsContrast();
    void applicationIconReadsOnDarkSurfaces();
    void keyboardPathsAreLabelled();
    void mainWindowSavesDemoSession();
    void sessionLibraryListsSessions();
    void sessionLibraryConfirmsDeletion();
    void sessionLibraryOpensSelection();
    void mainWindowSessionLibrary();
    void viewTransformKeepsAnchorAndBounds();
    void canvasMapsMarksThroughTheView();
    void mainWindowKeyboardView();
    void trayMenuClosesAndRestoresWindow();
    void trayUnavailableFallsBackToClose();
    void trayDisabledCreatesNoTray();
};

void BugshotTests::geometryMapsDipsToPixels()
{
    const QRectF fitted = fitRect(QSizeF(1000, 500), QSizeF(500, 500), 0);
    QCOMPARE(fitted.toAlignedRect(), QRect(0, 125, 500, 250));

    const QRect pixels = dipRectToPixels(QRectF(10.2, 10.2, 50.4, 50.4), QSizeF(100, 100),
                                         QSize(200, 200));
    QCOMPARE(pixels, QRect(20, 20, 102, 102));

    const QRect offset = dipRectToPixels(QRectF(1, 2, 3, 4), QSizeF(100, 100), QSize(200, 200),
                                         QPoint(100, 40));
    QCOMPARE(offset, QRect(102, 44, 6, 8));
}

void BugshotTests::viewportRoundTrip()
{
    const Viewport viewport = viewportFor(QSize(200, 100), QSize(600, 400), 20);
    QVERIFY(viewport.valid());
    const QSizeF imageSize(200, 100);
    const QPointF imagePoint(50, 25);
    const QPointF widgetPoint = imageToWidget(imagePoint, viewport, imageSize);
    const QPointF restored = widgetToImage(widgetPoint, viewport, imageSize);
    QVERIFY(QLineF(restored, imagePoint).length() < 1e-9);
}

void BugshotTests::documentHitTesting()
{
    Document document;
    document.setImage(blankImage(QSize(200, 120)));

    Annotation box;
    box.type = AnnotationType::Rectangle;
    box.points = {QPointF(20, 20), QPointF(80, 70)};
    document.addAnnotation(box);

    QCOMPARE(document.annotationAt(QPointF(30, 30), 3), 0);
    QCOMPARE(document.annotationAt(QPointF(150, 100), 3), -1);

    Annotation pin;
    pin.type = AnnotationType::Pin;
    pin.number = 1;
    pin.points = {QPointF(150, 50)};
    QCOMPARE(document.nextPinNumber(), 1);
    document.addAnnotation(pin);
    QCOMPARE(document.nextPinNumber(), 2);
    QCOMPARE(document.annotationAt(QPointF(151, 51), 3), 1);
}

void BugshotTests::commandsUndoRedo()
{
    Document document;
    document.setImage(blankImage(QSize(120, 80)));

    QUndoStack stack;
    Annotation annotation;
    annotation.type = AnnotationType::Arrow;
    annotation.points = {QPointF(10, 10), QPointF(90, 60)};

    stack.push(new AddAnnotationCommand(&document, annotation));
    QCOMPARE(document.annotationCount(), 1);
    stack.undo();
    QCOMPARE(document.annotationCount(), 0);
    stack.redo();
    QCOMPARE(document.annotationCount(), 1);

    stack.push(new SetCommentCommand(&document, 0, QStringLiteral("First note")));
    QCOMPARE(document.annotations().at(0).comment, QStringLiteral("First note"));
    stack.undo();
    QVERIFY(document.annotations().at(0).comment.isEmpty());

    stack.push(new RemoveAnnotationCommand(&document, 0));
    QCOMPARE(document.annotationCount(), 0);
    stack.undo();
    QCOMPARE(document.annotationCount(), 1);
    QCOMPARE(document.annotations().at(0).type, AnnotationType::Arrow);
}

void BugshotTests::redactionIsOpaque()
{
    QImage canvas = blankImage(QSize(120, 80), Qt::white);
    Annotation redaction;
    redaction.type = AnnotationType::Redaction;
    redaction.points = {QPointF(10, 10), QPointF(60, 50)};

    QPainter painter(&canvas);
    render::paint(painter, {redaction}, QRectF(0, 0, 120, 80), QSizeF(120, 80));
    painter.end();

    const QColor center = canvas.pixelColor(30, 30);
    QCOMPARE(center.alpha(), 255);
    QVERIFY(center.red() < 16);
    QVERIFY(center.green() < 16);
    QVERIFY(center.blue() < 16);
}

void BugshotTests::sessionRoundTrip()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    Document document;
    document.setImage(blankImage(QSize(96, 64)));
    Annotation arrow;
    arrow.type = AnnotationType::Arrow;
    arrow.points = {QPointF(8, 8), QPointF(80, 48)};
    arrow.comment = QStringLiteral("Arrow note");
    document.addAnnotation(arrow);

    const QString directory = temporary.filePath(QStringLiteral("session"));
    QString error;
    QVERIFY2(infra::saveSessionTo(document, directory, QStringLiteral("unit test"), &error),
             qPrintable(error));
    QVERIFY(QFile::exists(directory + QStringLiteral("/capture.png")));
    QVERIFY(QFile::exists(directory + QStringLiteral("/session.json")));

    Document loaded;
    QString source;
    QVERIFY2(infra::loadSession(directory, &loaded, &source, &error), qPrintable(error));
    QCOMPARE(loaded.image().size(), QSize(96, 64));
    QCOMPARE(loaded.annotationCount(), 1);
    QCOMPARE(loaded.annotations().at(0).type, AnnotationType::Arrow);
    QCOMPARE(loaded.annotations().at(0).comment, QStringLiteral("Arrow note"));
    QCOMPARE(source, QStringLiteral("unit test"));
}

void BugshotTests::uiaSnapshotRoundTrip()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    Document document;
    document.setImage(blankImage(QSize(96, 64)));

    UiaSnapshot snapshot;
    snapshot.available = true;
    snapshot.windowTitle = QStringLiteral("Orbit support console — 東京");
    snapshot.windowBounds = QRect(10, 20, 1280, 800);
    snapshot.elapsedMs = 42;
    snapshot.truncated = true;

    UiaNode window;
    window.name = QStringLiteral("Orbit");
    window.controlType = QStringLiteral("Window");
    window.automationId = QStringLiteral("main-window");
    window.className = QStringLiteral("OrbitWindow");
    window.bounds = snapshot.windowBounds;

    UiaNode button;
    button.name = QStringLiteral("Retry export");
    button.controlType = QStringLiteral("Button");
    button.automationId = QStringLiteral("retry-export");
    button.className = QStringLiteral("Button");
    button.bounds = QRect(974, 590, 180, 48);
    UiaNode text;
    text.name = QStringLiteral("Export fails at 125% scale");
    text.controlType = QStringLiteral("Text");
    text.bounds = QRect(980, 122, 260, 62);
    button.children.push_back(text);
    window.children.push_back(button);
    snapshot.roots.push_back(window);
    document.setUiaSnapshot(snapshot);

    const QString directory = temporary.filePath(QStringLiteral("session"));
    QString error;
    QVERIFY2(infra::saveSessionTo(document, directory, QStringLiteral("uia test"), &error),
             qPrintable(error));

    Document loaded;
    QVERIFY2(infra::loadSession(directory, &loaded, nullptr, &error), qPrintable(error));
    const UiaSnapshot &restored = loaded.uiaSnapshot();
    QVERIFY(restored.available);
    QCOMPARE(restored.windowTitle, snapshot.windowTitle);
    QCOMPARE(restored.windowBounds, snapshot.windowBounds);
    QCOMPARE(restored.elapsedMs, snapshot.elapsedMs);
    QVERIFY(restored.truncated);
    QCOMPARE(restored.nodeCount(), 3);
    QCOMPARE(restored.roots.at(0).children.at(0).automationId, QStringLiteral("retry-export"));
    QCOMPARE(restored.roots.at(0).children.at(0).children.at(0).name,
             QStringLiteral("Export fails at 125% scale"));

    const QString markdown = infra::documentToMarkdown(loaded, QStringLiteral("uia test"),
                                                       QDateTime::currentDateTime(),
                                                       QStringLiteral("capture.png"));
    QVERIFY(markdown.contains(QStringLiteral("## UI Automation")));
    QVERIFY(markdown.contains(QStringLiteral("Retry export")));
    QVERIFY(markdown.contains(QStringLiteral("#retry-export")));

    loaded.setImage(blankImage(QSize(32, 32)));
    QVERIFY(!loaded.uiaSnapshot().available);
}

void BugshotTests::uiaProbeReturnsTreeOrError()
{
#ifdef Q_OS_WIN
    const UiaSnapshot snapshot = platform::probeForegroundWindow(2, 50);
    if (!snapshot.available) {
        QSKIP(qPrintable(QStringLiteral("UI Automation unavailable in this session: %1")
                             .arg(snapshot.error)));
    }
    QVERIFY(snapshot.available);
    QVERIFY(snapshot.nodeCount() <= 50);
    QVERIFY(!snapshot.truncated || snapshot.nodeCount() == 50);
    QVERIFY(snapshot.elapsedMs >= 0);
#else
    QSKIP("UI Automation is implemented for Windows only.");
#endif
}

void BugshotTests::sessionRejectsTamperedHash()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    Document document;
    document.setImage(blankImage(QSize(32, 32)));
    const QString directory = temporary.filePath(QStringLiteral("session"));
    QString error;
    QVERIFY2(infra::saveSessionTo(document, directory, QStringLiteral("unit test"), &error),
             qPrintable(error));

    const QString manifestPath = directory + QStringLiteral("/session.json");
    QFile file(manifestPath);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonDocument json = QJsonDocument::fromJson(file.readAll());
    file.close();
    QVERIFY(json.isObject());

    QJsonObject root = json.object();
    QJsonObject image = root.value(QStringLiteral("image")).toObject();
    image.insert(QStringLiteral("sha256"), QString(64, QLatin1Char('0')));
    root.insert(QStringLiteral("image"), image);
    json = QJsonDocument(root);

    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(json.toJson(QJsonDocument::Indented));
    file.close();

    Document loaded;
    QVERIFY(!infra::loadSession(directory, &loaded, nullptr, &error));
    QVERIFY2(error.contains(QStringLiteral("hash")), qPrintable(error));
}

void BugshotTests::sessionRejectsEscapingImage()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    Document document;
    document.setImage(blankImage(QSize(32, 32)));
    const QString directory = temporary.filePath(QStringLiteral("session"));
    QString error;
    QVERIFY2(infra::saveSessionTo(document, directory, QStringLiteral("unit test"), &error),
             qPrintable(error));

    const QString manifestPath = directory + QStringLiteral("/session.json");
    QFile file(manifestPath);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonDocument json = QJsonDocument::fromJson(file.readAll());
    file.close();

    QJsonObject root = json.object();
    root.insert(QStringLiteral("imageFile"), QStringLiteral("../capture.png"));
    json = QJsonDocument(root);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(json.toJson(QJsonDocument::Indented));
    file.close();

    Document loaded;
    QVERIFY(!infra::loadSession(directory, &loaded, nullptr, &error));
    QVERIFY2(error.contains(QStringLiteral("escapes")), qPrintable(error));
}

void BugshotTests::bundleWritesAllArtifacts()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    Document document;
    document.setImage(blankImage(QSize(64, 48)));
    Annotation box;
    box.type = AnnotationType::Rectangle;
    box.points = {QPointF(4, 4), QPointF(40, 30)};
    box.comment = QStringLiteral("Bundle note");
    document.addAnnotation(box);

    QString error;
    QVERIFY2(infra::saveBundle(document, temporary.path(), QStringLiteral("unit capture"),
                               QStringLiteral("unit test"), &error),
             qPrintable(error));
    const QString base = temporary.filePath(QStringLiteral("unit-capture"));
    QVERIFY(QFile::exists(base + QStringLiteral(".png")));
    QVERIFY(QFile::exists(base + QStringLiteral(".md")));
    QVERIFY(QFile::exists(base + QStringLiteral(".json")));

    QFile markdown(base + QStringLiteral(".md"));
    QVERIFY(markdown.open(QIODevice::ReadOnly));
    QVERIFY(markdown.readAll().contains("Bundle note"));
    markdown.close();

    QFile jsonFile(base + QStringLiteral(".json"));
    QVERIFY(jsonFile.open(QIODevice::ReadOnly));
    const QJsonDocument json = QJsonDocument::fromJson(jsonFile.readAll());
    QVERIFY(json.isObject());
    QCOMPARE(json.object().value(QStringLiteral("imageFile")).toString(),
             QStringLiteral("unit-capture.png"));
}

void BugshotTests::asyncProbeRunsOffTheGuiThread()
{
    UiaProbeRunner runner;
    runner.setProbe([] {
        QThread::msleep(50);
        UiaSnapshot snapshot;
        snapshot.available = true;
        snapshot.windowTitle =
            QThread::currentThread() == QCoreApplication::instance()->thread()
                ? QStringLiteral("gui")
                : QStringLiteral("worker");
        return snapshot;
    });

    QSignalSpy started(&runner, &UiaProbeRunner::started);
    QSignalSpy finished(&runner, &UiaProbeRunner::finished);
    QVERIFY(started.isValid());
    QVERIFY(finished.isValid());

    QVERIFY(runner.start());
    QVERIFY(!runner.start());
    QCOMPARE(started.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);

    const UiaSnapshot snapshot = finished.takeFirst().at(0).value<UiaSnapshot>();
    QVERIFY(snapshot.available);
    QCOMPARE(snapshot.windowTitle, QStringLiteral("worker"));
    QTRY_VERIFY(!runner.isRunning());
}

#ifdef Q_OS_WIN
void BugshotTests::asyncWindowCaptureRunsOffTheGuiThread()
{
    WindowCaptureRunner runner;
    std::atomic<QThread *> captureThread{nullptr};
    const QImage image = blankImage(QSize(16, 12), QColor(10, 20, 30));
    runner.setCapture([&captureThread, image](HWND) {
        captureThread.store(QThread::currentThread());
        QThread::msleep(50);
        platform::CaptureResult result;
        result.ok = true;
        result.image = image;
        result.physicalRect = QRect(100, 200, 16, 12);
        return result;
    });

    QSignalSpy started(&runner, &WindowCaptureRunner::started);
    QSignalSpy finished(&runner, &WindowCaptureRunner::finished);
    QVERIFY(started.isValid());
    QVERIFY(finished.isValid());

    QVERIFY(runner.start(reinterpret_cast<HWND>(quintptr(1)), QStringLiteral("Synthetic window")));
    QVERIFY(!runner.start(reinterpret_cast<HWND>(quintptr(1)), QStringLiteral("Synthetic window")));
    QCOMPARE(started.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);

    const WindowCaptureOutcome outcome =
        finished.takeFirst().at(0).value<WindowCaptureOutcome>();
    QVERIFY(outcome.ok);
    QCOMPARE(outcome.title, QStringLiteral("Synthetic window"));
    QCOMPARE(outcome.image.size(), QSize(16, 12));
    QCOMPARE(outcome.physicalRect, QRect(100, 200, 16, 12));
    QVERIFY(captureThread.load() != nullptr);
    QVERIFY(captureThread.load() != QCoreApplication::instance()->thread());
    QTRY_VERIFY(!runner.isRunning());
}
#endif

void BugshotTests::sessionPreservesCreatedAt()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    const QDateTime createdAt =
        QDateTime::fromString(QStringLiteral("2024-03-04T05:06:07.890+08:00"), Qt::ISODateWithMs);
    QVERIFY(createdAt.isValid());

    Document document;
    document.setImage(blankImage(QSize(40, 30)));
    document.setCreatedAt(createdAt);

    const QString directory = temporary.filePath(QStringLiteral("session"));
    QString error;
    QVERIFY2(infra::saveSessionTo(document, directory, QStringLiteral("timestamp test"), &error),
             qPrintable(error));

    Document loaded;
    QVERIFY2(infra::loadSession(directory, &loaded, nullptr, &error), qPrintable(error));
    QCOMPARE(loaded.createdAt().toUTC(), createdAt.toUTC());
    QCOMPARE(loaded.createdAt().offsetFromUtc(), createdAt.offsetFromUtc());

    QVERIFY2(infra::saveBundle(loaded, temporary.path(), QStringLiteral("timestamped"),
                               QStringLiteral("timestamp test"), &error),
             qPrintable(error));

    QFile jsonFile(temporary.filePath(QStringLiteral("timestamped.json")));
    QVERIFY(jsonFile.open(QIODevice::ReadOnly));
    const QJsonObject root = QJsonDocument::fromJson(jsonFile.readAll()).object();
    const QDateTime bundledCreatedAt =
        QDateTime::fromString(root.value(QStringLiteral("createdAt")).toString(), Qt::ISODateWithMs);
    QVERIFY(bundledCreatedAt.isValid());
    QCOMPARE(bundledCreatedAt.toUTC(), createdAt.toUTC());

    QFile markdown(temporary.filePath(QStringLiteral("timestamped.md")));
    QVERIFY(markdown.open(QIODevice::ReadOnly));
    QVERIFY(markdown.readAll().contains("Captured: 2024-03-04T05:06:07"));
}

void BugshotTests::desktopCaptureProducesFrame()
{
#ifdef Q_OS_WIN
    const platform::DesktopFrame frame = platform::captureDesktop();
    if (frame.monitors.isEmpty())
        QSKIP("No display is attached to this session.");
    QVERIFY2(frame.ok(), qPrintable(frame.error));
    QCOMPARE(frame.image.size(), frame.physical.size());
    QCOMPARE(frame.image.format(), QImage::Format_RGB32);
    for (int i = 0; i < frame.monitors.size(); ++i) {
        const QImage slice = platform::sliceForMonitor(frame, i);
        QVERIFY2(!slice.isNull(), qPrintable(QStringLiteral("monitor %1 has no slice").arg(i)));
    }
#else
    QSKIP("Desktop capture is implemented for Windows only.");
#endif
}

void BugshotTests::regionOverlayCropsPhysicalPixels()
{
    QImage desktop(1600, 900, QImage::Format_RGB32);
    desktop.fill(QColor(QStringLiteral("#F6EEDB")));
    QPainter painter(&desktop);
    painter.fillRect(QRect(800, 0, 800, 900), QColor(QStringLiteral("#4238FF")));
    painter.end();

    platform::MonitorInfo monitor;
    monitor.name = QStringLiteral("TEST");
    monitor.physical = QRect(0, 0, 1600, 900);
    monitor.logical = QRect(0, 0, 800, 450);
    monitor.dpr = 2.0;

    auto *overlay = new CaptureOverlay(desktop, monitor);
    QSignalSpy spy(overlay, &CaptureOverlay::regionSelected);
    QVERIFY(spy.isValid());

    QTest::mousePress(overlay, Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
    QTest::mouseMove(overlay, QPoint(300, 300));
    QTest::mouseRelease(overlay, Qt::LeftButton, Qt::NoModifier, QPoint(300, 300));

    QCOMPARE(spy.count(), 1);
    const QList<QVariant> arguments = spy.takeFirst();
    const QImage selected = arguments.at(0).value<QImage>();
    QCOMPARE(selected.size(), QSize(400, 400));
    QCOMPARE(arguments.at(1).toRect(), QRect(200, 200, 400, 400));
    QCOMPARE(selected.pixelColor(0, 0), QColor(QStringLiteral("#F6EEDB")));
    QCOMPARE(selected.pixelColor(399, 399), QColor(QStringLiteral("#F6EEDB")));
}

void BugshotTests::dndlTokensDriveTheInterface()
{
    QCOMPARE(QString::fromLatin1(dndl::tokens::kVersion), QStringLiteral("2.0.1"));
    QCOMPARE(ui::dndl::bg(), QColor(QStringLiteral("#E9E3D2")));
    QCOMPARE(ui::dndl::ink(), QColor(QStringLiteral("#12101F")));
    QCOMPARE(ui::dndl::primary(), QColor(QStringLiteral("#4238FF")));
    QCOMPARE(ui::dndl::focus(), QColor(QStringLiteral("#E4FF4F")));
    QCOMPARE(ui::dndl::focusRing(), QColor(QStringLiteral("#12101F")));
    QCOMPARE(ui::dndl::kMeasureRail, 84);
    QCOMPARE(ui::dndl::kMeasureTop, 62);
    QCOMPARE(ui::dndl::kControlHeight, 40);
    QVERIFY(qAbs(ui::dndl::line().alphaF() - 0.16) < 0.01);
    QCOMPARE(ui::dndl::edge(), 1.5);

    const QString sheet = ui::dndl::styleSheet();
    QVERIFY(sheet.contains(ui::dndl::cssColor("--sys-primary"), Qt::CaseInsensitive));
    QVERIFY(sheet.contains(ui::dndl::cssColor("--sys-bg"), Qt::CaseInsensitive));
    QVERIFY(!sheet.contains(QStringLiteral("gradient")));
    QVERIFY(!sheet.contains(QStringLiteral("blur")));

    MainWindow window;
    QCOMPARE(window.size(), QSize(1440, 900));
    QCOMPARE(window.minimumSize(), QSize(980, 640));
    QVERIFY(!ui::toolIcon(QStringLiteral("pin")).isNull());
}

void BugshotTests::dndlTextPairsMeetContrast()
{
    const auto contrast = [](const QColor &foreground, const QColor &background) {
        const qreal lighter = qMax(relativeLuminance(foreground), relativeLuminance(background));
        const qreal darker = qMin(relativeLuminance(foreground), relativeLuminance(background));
        return (lighter + 0.05) / (darker + 0.05);
    };

    // Every pair below is a foreground/background combination the stylesheet actually
    // paints. WCAG AA for normal text is 4.5:1; muted body copy sits at 4.7-5.3, so the
    // margin is thin and a token change can silently break it.
    const struct {
        const char *name;
        QColor foreground;
        QColor background;
    } pairs[] = {
        {"ink on surface", ui::dndl::ink(), ui::dndl::surface()},
        {"ink on surface-2", ui::dndl::ink(), ui::dndl::surface2()},
        {"muted on surface", ui::dndl::muted(), ui::dndl::surface()},
        {"muted on surface-2", ui::dndl::muted(), ui::dndl::surface2()},
        {"primary on surface", ui::dndl::primary(), ui::dndl::surface()},
        {"on-primary on primary", ui::dndl::onPrimary(), ui::dndl::primary()},
        {"ink on focus", ui::dndl::ink(), ui::dndl::focus()},
        {"ink on coral", ui::dndl::ink(), ui::dndl::coral()},
        {"coral-deep on surface", ui::dndl::coralDeep(), ui::dndl::surface()},
        {"coral-deep on surface-2", ui::dndl::coralDeep(), ui::dndl::surface2()},
    };

    for (const auto &pair : pairs) {
        const qreal ratio = contrast(pair.foreground, pair.background);
        QVERIFY2(ratio >= 4.5, qPrintable(QStringLiteral("%1 is %2:1")
                                              .arg(QString::fromLatin1(pair.name))
                                              .arg(ratio, 0, 'f', 2)));
    }

    const QString sheet = ui::dndl::styleSheet();
    QVERIFY2(!QRegularExpression(QStringLiteral("@[A-Z_]+@")).match(sheet).hasMatch(),
             "unreplaced placeholder left in the stylesheet");
}

void BugshotTests::dndlFocusRingMeetsContrast()
{
    const auto contrast = [](const QColor &foreground, const QColor &background) {
        const qreal lighter = qMax(relativeLuminance(foreground), relativeLuminance(background));
        const qreal darker = qMin(relativeLuminance(foreground), relativeLuminance(background));
        return (lighter + 0.05) / (darker + 0.05);
    };

    QVERIFY(ui::dndl::focusRing().isValid());

    // WCAG 2.2 SC 1.4.11 wants 3:1 for focus indicators. Filled buttons paint the
    // ring against their own fill, not the page, so each variant needs its own pair.
    const struct {
        const char *name;
        QColor foreground;
        QColor background;
    } pairs[] = {
        {"focus ring on surface", ui::dndl::focusRing(), ui::dndl::surface()},
        {"focus ring on surface-2", ui::dndl::focusRing(), ui::dndl::surface2()},
        {"focus ring on bg", ui::dndl::focusRing(), ui::dndl::bg()},
        {"accent ring on accent fill", ui::dndl::primary(), ui::dndl::focus()},
        {"primary ring on primary fill", ui::dndl::onPrimary(), ui::dndl::primary()},
        {"danger focus fill change", ui::dndl::ink(), ui::dndl::coral()},
    };

    for (const auto &pair : pairs) {
        const qreal ratio = contrast(pair.foreground, pair.background);
        QVERIFY2(ratio >= 3.0, qPrintable(QStringLiteral("%1 is %2:1")
                                              .arg(QString::fromLatin1(pair.name))
                                              .arg(ratio, 0, 'f', 2)));
    }
}

void BugshotTests::applicationIconReadsOnDarkSurfaces()
{
    const QIcon icon = ui::applicationIcon();
    QVERIFY(!icon.isNull());

    for (const int size : {16, 24, 32, 48}) {
        const QImage image = icon.pixmap(QSize(size, size), 1.0).toImage()
                                 .convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(image.size(), QSize(size, size));

        int opaque = 0;
        int dark = 0;
        int bright = 0;
        qreal minimum = 1.0;
        qreal maximum = 0.0;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const QColor color = image.pixelColor(x, y);
                if (color.alpha() < 250)
                    continue;
                ++opaque;
                const qreal value = relativeLuminance(color);
                minimum = qMin(minimum, value);
                maximum = qMax(maximum, value);
                if (value <= 0.05)
                    ++dark;
                if (value >= 0.5)
                    ++bright;
            }
        }

        QVERIFY2(opaque >= size * size * 3 / 5, qPrintable(QStringLiteral("size %1 opaque %2")
                                                              .arg(size).arg(opaque)));
        QVERIFY2(dark >= size * size / 2, qPrintable(QStringLiteral("size %1 dark %2")
                                                         .arg(size).arg(dark)));
        QVERIFY2(bright >= size * size / 50, qPrintable(QStringLiteral("size %1 bright %2")
                                                            .arg(size).arg(bright)));
        const qreal contrast = (maximum + 0.05) / (minimum + 0.05);
        QVERIFY2(contrast >= 4.5, qPrintable(QStringLiteral("size %1 contrast %2")
                                                .arg(size).arg(contrast)));

        QImage composed(size, size, QImage::Format_ARGB32_Premultiplied);
        composed.fill(QColor(QStringLiteral("#202020")));
        QPainter painter(&composed);
        painter.drawImage(0, 0, image);
        painter.end();
        int visible = 0;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                if (relativeLuminance(composed.pixelColor(x, y)) >= 0.35)
                    ++visible;
            }
        }
        QVERIFY2(visible >= size * size / 50, qPrintable(QStringLiteral("size %1 visible %2")
                                                             .arg(size).arg(visible)));
        qInfo().nospace() << "icon " << size << "px opaque=" << opaque << " dark=" << dark
                          << " bright=" << bright << " contrast="
                          << QString::number(contrast, 'f', 2) << " visible=" << visible;
    }
}

void BugshotTests::keyboardPathsAreLabelled()
{
    MainWindow window;
    QList<QKeySequence> keys;
    const auto shortcuts = window.findChildren<QShortcut *>();
    for (QShortcut *shortcut : shortcuts) {
        keys.append(shortcut->key());
    }
    const QList<QKeySequence> expected = {
        QKeySequence(QStringLiteral("Ctrl+S")),
        QKeySequence(QStringLiteral("Ctrl+O")),
        QKeySequence(QStringLiteral("Ctrl+L")),
        QKeySequence(QStringLiteral("Ctrl+Shift+E")),
        QKeySequence(QStringLiteral("Ctrl+Shift+1")),
        QKeySequence(QStringLiteral("Ctrl+Shift+2")),
        QKeySequence(Qt::CTRL | Qt::Key_0),
        QKeySequence(Qt::CTRL | Qt::Key_1),
        QKeySequence(Qt::CTRL | Qt::Key_Plus),
        QKeySequence(Qt::CTRL | Qt::Key_Minus),
    };
    for (const QKeySequence &key : expected) {
        QVERIFY2(keys.contains(key), qPrintable(key.toString()));
    }

    int checkableTools = 0;
    const auto buttons = window.findChildren<QToolButton *>();
    for (QToolButton *button : buttons) {
        if (!button->isCheckable()) {
            continue;
        }
        ++checkableTools;
        QVERIFY2(!button->accessibleName().isEmpty(), qPrintable(button->toolTip()));
    }
    QCOMPARE(checkableTools, 6);
}

void BugshotTests::mainWindowSavesDemoSession()
{
    QStandardPaths::setTestModeEnabled(true);
    const QString root = infra::sessionsRoot();
    QDir(root).removeRecursively();

    MainWindow window;
    window.loadDemoDocument();

    QPushButton *save = nullptr;
    const auto buttons = window.findChildren<QPushButton *>();
    for (QPushButton *button : buttons) {
        if (button->text() == QStringLiteral("SAVE")) {
            save = button;
            break;
        }
    }
    QVERIFY(save != nullptr);
    save->click();

    QDir sessions(root);
    const QStringList names = sessions.entryList(QDir::Dirs | QDir::NoDotAndDotDot,
                                                 QDir::Name | QDir::Reversed);
    QVERIFY2(!names.isEmpty(), qPrintable(root));
    const QString directory = sessions.filePath(names.first());

    Document loaded;
    QString source;
    QString error;
    QVERIFY2(infra::loadSession(directory, &loaded, &source, &error), qPrintable(error));
    QCOMPARE(loaded.image().size(), QSize(1280, 800));
    QCOMPARE(loaded.annotationCount(), 5);
    QCOMPARE(source, QStringLiteral("Demo · Orbit support console"));
    QDir(root).removeRecursively();
}

void BugshotTests::sessionLibraryListsSessions()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString root = temporary.filePath(QStringLiteral("sessions"));
    QVERIFY(QDir().mkpath(root));

    const auto save = [&](const QString &name, const QSize &size, const QDateTime &createdAt,
                          int marks) {
        Document document;
        document.setImage(blankImage(size));
        document.setCreatedAt(createdAt);
        for (int i = 0; i < marks; ++i) {
            Annotation mark;
            mark.type = AnnotationType::Rectangle;
            mark.points = {QPointF(2 + i, 2), QPointF(30 + i, 24)};
            mark.comment = QStringLiteral("mark %1").arg(i + 1);
            document.addAnnotation(mark);
        }
        QString error;
        return infra::saveSessionTo(document, root + QLatin1Char('/') + name, name, &error);
    };

    QVERIFY(save(QStringLiteral("older"), QSize(80, 40),
                 QDateTime(QDate(2026, 1, 1), QTime(12, 0)), 1));
    QVERIFY(save(QStringLiteral("newer"), QSize(120, 60),
                 QDateTime(QDate(2026, 2, 1), QTime(12, 0)), 2));

    QVERIFY(QDir().mkpath(root + QStringLiteral("/broken")));
    QFile broken(root + QStringLiteral("/broken/session.json"));
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("{ not json");
    broken.close();
    QVERIFY(QDir().mkpath(root + QStringLiteral("/empty")));

    QString error;
    const QVector<infra::SessionEntry> entries = infra::listSessions(root, &error);
    QCOMPARE(entries.size(), 4);
    QCOMPARE(entries.at(0).name, QStringLiteral("newer"));
    QVERIFY(!entries.at(0).corrupt);
    QCOMPARE(entries.at(0).imageSize, QSize(120, 60));
    QCOMPARE(entries.at(0).markCount, 2);
    QCOMPARE(entries.at(1).name, QStringLiteral("older"));
    int corrupt = 0;
    for (const infra::SessionEntry &entry : entries) {
        if (entry.corrupt) {
            ++corrupt;
            QVERIFY(!entry.error.isEmpty());
            QVERIFY(entry.imagePath.isEmpty());
        }
    }
    QCOMPARE(corrupt, 2);

    const QString outside = temporary.filePath(QStringLiteral("outside"));
    Document outsideDocument;
    outsideDocument.setImage(blankImage(QSize(32, 32)));
    QVERIFY2(infra::saveSessionTo(outsideDocument, outside, QStringLiteral("outside"),
                                  &error),
             qPrintable(error));
    QVERIFY(!infra::deleteSession(root, outside, &error));
    QVERIFY(QDir(outside).exists());
    QVERIFY(!infra::deleteSession(root, root + QStringLiteral("/../outside"), &error));
    QVERIFY(QDir(outside).exists());
    QVERIFY(!infra::deleteSession(root, root + QStringLiteral("/newer/../older"), &error));
    QVERIFY(QDir(root + QStringLiteral("/older")).exists());
    QVERIFY2(infra::deleteSession(root, root + QStringLiteral("/older"), &error),
             qPrintable(error));
    QVERIFY(!QDir(root + QStringLiteral("/older")).exists());
}

void BugshotTests::sessionLibraryConfirmsDeletion()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString root = temporary.filePath(QStringLiteral("sessions"));
    QVERIFY(QDir().mkpath(root));
    const QString session = root + QStringLiteral("/only");
    Document document;
    document.setImage(blankImage(QSize(64, 48)));
    QString error;
    QVERIFY2(infra::saveSessionTo(document, session, QStringLiteral("only"), &error),
             qPrintable(error));

    SessionLibrary library(root);
    library.resize(1000, 620);
    library.show();
    QVERIFY(QTest::qWaitForWindowExposed(&library));

    auto *tree = library.findChild<QTreeWidget *>(QStringLiteral("SessionTree"));
    QVERIFY(tree != nullptr);
    QCOMPARE(tree->topLevelItemCount(), 1);
    tree->setCurrentItem(tree->topLevelItem(0));

    auto *deleteButton = library.findChild<QPushButton *>(QStringLiteral("Danger"));
    auto *confirmPanel = library.findChild<QWidget *>(QStringLiteral("ConfirmPanel"));
    auto *cancelButton = library.findChild<QPushButton *>(QStringLiteral("CancelDeleteButton"));
    auto *confirmDelete =
        library.findChild<QPushButton *>(QStringLiteral("ConfirmDeleteButton"));
    QVERIFY(deleteButton != nullptr);
    QVERIFY(confirmPanel != nullptr);
    QVERIFY(cancelButton != nullptr);
    QVERIFY(confirmDelete != nullptr);
    QVERIFY(deleteButton->isEnabled());

    deleteButton->click();
    QVERIFY(confirmPanel->isVisible());
    QVERIFY(QDir(session).exists());
    cancelButton->click();
    QVERIFY(!confirmPanel->isVisible());
    QVERIFY(QDir(session).exists());

    deleteButton->click();
    QVERIFY(confirmPanel->isVisible());
    QVERIFY(confirmDelete->isVisible());
    confirmDelete->click();
    QVERIFY(!QDir(session).exists());
    QCOMPARE(tree->topLevelItemCount(), 0);
    auto *stack = library.findChild<QStackedWidget *>(QStringLiteral("LibraryStack"));
    QVERIFY(stack != nullptr);
    QCOMPARE(stack->currentIndex(), 1);
}

void BugshotTests::sessionLibraryOpensSelection()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString root = temporary.filePath(QStringLiteral("sessions"));
    QVERIFY(QDir().mkpath(root));
    const QString session = root + QStringLiteral("/only");
    Document document;
    document.setImage(blankImage(QSize(64, 48)));
    QString error;
    QVERIFY2(infra::saveSessionTo(document, session, QStringLiteral("only"), &error),
             qPrintable(error));

    SessionLibrary library(root);
    library.resize(1000, 620);
    library.show();
    QVERIFY(QTest::qWaitForWindowExposed(&library));
    auto *tree = library.findChild<QTreeWidget *>(QStringLiteral("SessionTree"));
    QVERIFY(tree != nullptr);
    tree->setCurrentItem(tree->topLevelItem(0));

    QPushButton *openButton = nullptr;
    const auto buttons = library.findChildren<QPushButton *>();
    for (QPushButton *button : buttons) {
        if (button->text() == QStringLiteral("OPEN")) {
            openButton = button;
            break;
        }
    }
    QVERIFY(openButton != nullptr);
    QSignalSpy spy(&library, &SessionLibrary::openRequested);
    openButton->click();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toString(), session);
}

void BugshotTests::mainWindowSessionLibrary()
{
    QStandardPaths::setTestModeEnabled(true);
    const QString root = infra::sessionsRoot();
    QDir(root).removeRecursively();

    MainWindow window(nullptr, false, false);
    window.resize(1200, 800);
    window.loadDemoDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QPushButton *save = nullptr;
    const auto buttons = window.findChildren<QPushButton *>();
    for (QPushButton *button : buttons) {
        if (button->text() == QStringLiteral("SAVE")) {
            save = button;
            break;
        }
    }
    QVERIFY(save != nullptr);
    save->click();
    QCOMPARE(QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 1);

    window.showSessionLibrary();
    auto *stack = window.findChild<QStackedWidget *>(QStringLiteral("BodyStack"));
    QVERIFY(stack != nullptr);
    QCOMPARE(stack->currentWidget()->objectName(), QStringLiteral("SessionLibraryPage"));
    auto *tree = window.findChild<QTreeWidget *>(QStringLiteral("SessionTree"));
    QVERIFY(tree != nullptr);
    QCOMPARE(tree->topLevelItemCount(), 1);
    tree->setCurrentItem(tree->topLevelItem(0));

    auto *library = window.findChild<SessionLibrary *>();
    QVERIFY(library != nullptr);
    QPushButton *openButton = nullptr;
    const auto libraryButtons = library->findChildren<QPushButton *>();
    for (QPushButton *button : libraryButtons) {
        if (button->text() == QStringLiteral("OPEN")) {
            openButton = button;
            break;
        }
    }
    QVERIFY(openButton != nullptr);
    openButton->click();
    QCOMPARE(stack->currentWidget()->objectName(), QStringLiteral("EditorPage"));
    QCOMPARE(window.document().image().size(), QSize(1280, 800));
    QCOMPARE(window.document().annotationCount(), 5);
    QDir(root).removeRecursively();
}

void BugshotTests::trayMenuClosesAndRestoresWindow()
{
    MainWindow window(nullptr, true, true);
    window.show();

    auto *tray = window.findChild<QSystemTrayIcon *>(QStringLiteral("TrayIcon"));
    QVERIFY(tray != nullptr);
    QVERIFY(!tray->icon().isNull());
    QVERIFY(!QApplication::windowIcon().isNull());
    QCOMPARE(tray->icon().cacheKey(), QApplication::windowIcon().cacheKey());

    QMenu *menu = tray->contextMenu();
    QVERIFY(menu != nullptr);
    auto *showHide = window.findChild<QAction *>(QStringLiteral("TrayShowHide"));
    auto *capture = window.findChild<QAction *>(QStringLiteral("TrayCapture"));
    auto *region = window.findChild<QAction *>(QStringLiteral("TrayRegion"));
    auto *quit = window.findChild<QAction *>(QStringLiteral("TrayQuit"));
    QVERIFY(showHide != nullptr);
    QVERIFY(capture != nullptr);
    QVERIFY(region != nullptr);
    QVERIFY(quit != nullptr);
    QCOMPARE(capture->text(), QStringLiteral("Capture"));
    QCOMPARE(region->text(), QStringLiteral("Region"));
    QCOMPARE(quit->text(), QStringLiteral("Quit"));
    QCOMPARE(showHide->text(), QStringLiteral("Hide"));

    window.showMinimized();
    QCoreApplication::processEvents();
    QVERIFY(window.isMinimized());
    menu->popup(QPoint(0, 0));
    QCoreApplication::processEvents();
    QCOMPARE(showHide->text(), QStringLiteral("Show"));
    menu->hide();

    showHide->trigger();
    QVERIFY(window.isVisible());
    QVERIFY(!window.isMinimized());
    QCOMPARE(showHide->text(), QStringLiteral("Hide"));

    showHide->trigger();
    QVERIFY(!window.isVisible());
    QCOMPARE(showHide->text(), QStringLiteral("Show"));

    showHide->trigger();
    QVERIFY(window.isVisible());
    QCOMPARE(showHide->text(), QStringLiteral("Hide"));

    QVERIFY(!window.close());
    QVERIFY(!window.isVisible());
    QCOMPARE(showHide->text(), QStringLiteral("Show"));

    QSignalSpy quitSpy(&window, &MainWindow::quitRequested);
    quit->trigger();
    QCOMPARE(quitSpy.count(), 1);
    QVERIFY(!window.isVisible());
}

void BugshotTests::trayUnavailableFallsBackToClose()
{
    MainWindow window(nullptr, true, false);
    window.setAttribute(Qt::WA_QuitOnClose, false);
    window.show();
    QVERIFY(window.findChild<QSystemTrayIcon *>(QStringLiteral("TrayIcon")) == nullptr);
    QVERIFY(window.close());
    QVERIFY(!window.isVisible());
}

void BugshotTests::trayDisabledCreatesNoTray()
{
    MainWindow window(nullptr, false, true);
    window.setAttribute(Qt::WA_QuitOnClose, false);
    window.show();
    QVERIFY(window.findChild<QSystemTrayIcon *>(QStringLiteral("TrayIcon")) == nullptr);
    QVERIFY(window.close());
    QVERIFY(!window.isVisible());
}

void BugshotTests::viewTransformKeepsAnchorAndBounds()
{
    const QSizeF image(1000, 500);
    const QSizeF widget(600, 400);
    const Viewport fitted = viewportFor(image.toSize(), widget.toSize(), 0);
    QVERIFY(fitted.valid());

    const QPointF anchor(240, 170);
    const QPointF imagePoint = widgetToImage(anchor, fitted, image);
    const QPointF pan = panForAnchor(image, widget, fitted.scale, QPointF(), 1.4, anchor);
    const Viewport zoomed{imageRectAtScale(image, widget, 1.4, pan), 1.4};
    QVERIFY(QLineF(imageToWidget(imagePoint, zoomed, image), anchor).length() < 1e-9);

    const QPointF high = clampPan(image, widget, 1.4, QPointF(1e6, 1e6), 96);
    const QRectF highRect = imageRectAtScale(image, widget, 1.4, high);
    QCOMPARE(highRect.size(), QSizeF(1400, 700));
    QVERIFY2(qAbs(highRect.left() - (widget.width() - 96)) < 1e-9,
             qPrintable(QStringLiteral("left %1").arg(highRect.left())));
    QVERIFY2(qAbs(highRect.top() - (widget.height() - 96)) < 1e-9,
             qPrintable(QStringLiteral("top %1").arg(highRect.top())));

    const QPointF low = clampPan(image, widget, 1.4, QPointF(-1e6, -1e6), 96);
    const QRectF lowRect = imageRectAtScale(image, widget, 1.4, low);
    QVERIFY(qAbs(lowRect.right() - 96) < 1e-9);
    QVERIFY(qAbs(lowRect.bottom() - 96) < 1e-9);

    const QPointF roundTrip = imageToWidget(QPointF(400, 200), fitted, image);
    QVERIFY(QLineF(widgetToImage(roundTrip, fitted, image), QPointF(400, 200)).length() < 1e-9);
}

void BugshotTests::canvasMapsMarksThroughTheView()
{
    Document document;
    document.setImage(blankImage(QSize(200, 100)));

    Annotation box;
    box.type = AnnotationType::Rectangle;
    box.points = {QPointF(20, 20), QPointF(80, 70)};
    document.addAnnotation(box);

    CanvasWidget canvas(&document);
    canvas.resize(500, 300);
    canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));

    const QSizeF image(200, 100);
    QCOMPARE(qRound(canvas.zoomPercent()), 210);
    QVERIFY(canvas.isFitToWindow());

    const QPointF anchor(250, 150);
    const QPointF imagePoint = widgetToImage(anchor, canvas.viewport(), image);
    canvas.setZoomPercent(100, anchor);
    QVERIFY(!canvas.isFitToWindow());
    QVERIFY(qAbs(canvas.zoomPercent() - 100) < 1e-6);
    QVERIFY(QLineF(imageToWidget(imagePoint, canvas.viewport(), image), anchor).length() < 1e-6);

    canvas.setZoomPercent(800, anchor);
    QCOMPARE(qRound(canvas.zoomPercent()), 800);
    canvas.setPan(QPointF(1e6, 1e6));
    QRectF rect = canvas.viewport().imageRect;
    QVERIFY(qAbs(rect.left() - (canvas.width() - 96)) < 1e-6);
    QVERIFY(qAbs(rect.top() - (canvas.height() - 96)) < 1e-6);

    canvas.setPan(QPointF(-1e6, -1e6));
    rect = canvas.viewport().imageRect;
    QVERIFY(qAbs(rect.right() - 96) < 1e-6);
    QVERIFY(qAbs(rect.bottom() - 96) < 1e-6);

    canvas.setZoomPercent(900, anchor);
    QCOMPARE(qRound(canvas.zoomPercent()), 800);
    canvas.setZoomPercent(1, anchor);
    QCOMPARE(qRound(canvas.zoomPercent()), 10);
    canvas.fitToWindow();
    QCOMPARE(qRound(canvas.zoomPercent()), 210);
    QVERIFY(canvas.isFitToWindow());

    canvas.setZoomPercent(200, anchor);
    canvas.setPan(QPointF(-40, 10));
    canvas.setTool(CanvasWidget::Tool::Select);
    const Viewport view = canvas.viewport();
    const QPointF hit = imageToWidget(QPointF(30, 30), view, image);
    QTest::mouseClick(&canvas, Qt::LeftButton, Qt::NoModifier, hit.toPoint());
    QCOMPARE(document.selectedIndex(), 0);

    canvas.setTool(CanvasWidget::Tool::Rectangle);
    Annotation captured;
    bool gotAnnotation = false;
    QObject::connect(&canvas, &CanvasWidget::annotationRequested, &canvas,
                     [&](const Annotation &annotation) {
                         captured = annotation;
                         gotAnnotation = true;
                     });
    const QPointF startWidget = imageToWidget(QPointF(100, 50), view, image);
    const QPointF endWidget = imageToWidget(QPointF(160, 90), view, image);
    QTest::mousePress(&canvas, Qt::LeftButton, Qt::NoModifier, startWidget.toPoint());
    QTest::mouseMove(&canvas, endWidget.toPoint(), 5);
    QTest::mouseRelease(&canvas, Qt::LeftButton, Qt::NoModifier, endWidget.toPoint());

    QVERIFY(gotAnnotation);
    QCOMPARE(captured.type, AnnotationType::Rectangle);
    QCOMPARE(captured.points.size(), 2);
    QVERIFY2(QLineF(captured.points.at(0), QPointF(100, 50)).length() < 1.5,
             qPrintable(QStringLiteral("start %1,%2")
                            .arg(captured.points.at(0).x()).arg(captured.points.at(0).y())));
    QVERIFY2(QLineF(captured.points.at(1), QPointF(160, 90)).length() < 1.5,
             qPrintable(QStringLiteral("end %1,%2")
                            .arg(captured.points.at(1).x()).arg(captured.points.at(1).y())));
}

void BugshotTests::mainWindowKeyboardView()
{
    MainWindow window(nullptr, false, false);
    window.loadDemoDocument();
    window.resize(1440, 900);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QCoreApplication::processEvents();

    auto *canvas = window.findChild<CanvasWidget *>(QStringLiteral("Canvas"));
    QVERIFY(canvas != nullptr);
    QCOMPARE(window.document().annotationCount(), 5);

    canvas->setZoomPercent(200, canvas->rect().center());
    canvas->setPan(QPointF(500, 300));
    const Viewport view = canvas->viewport();
    const QSizeF imageSize(window.document().image().size());
    const QPointF startWidget(canvas->width() / 2.0 - 100, canvas->height() / 2.0 - 60);
    const QPointF endWidget(canvas->width() / 2.0 + 100, canvas->height() / 2.0 + 60);
    const QPointF startImage = widgetToImage(startWidget, view, imageSize);
    const QPointF endImage = widgetToImage(endWidget, view, imageSize);

    canvas->setTool(CanvasWidget::Tool::Rectangle);
    QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, startWidget.toPoint());
    QTest::mouseMove(canvas, endWidget.toPoint(), 5);
    QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, endWidget.toPoint());
    QCOMPARE(window.document().annotationCount(), 6);
    const Annotation added = window.document().annotations().last();
    QVERIFY(QLineF(added.points.first(), startImage).length() < 1.5);
    QVERIFY(QLineF(added.points.last(), endImage).length() < 1.5);

    QAction *undo = nullptr;
    QAction *redo = nullptr;
    const auto actions = window.findChildren<QAction *>();
    for (QAction *action : actions) {
        if (action->shortcut() == QKeySequence::Undo) {
            undo = action;
        } else if (action->shortcut() == QKeySequence::Redo) {
            redo = action;
        }
    }
    QVERIFY(undo != nullptr);
    QVERIFY(redo != nullptr);
    undo->trigger();
    QCOMPARE(window.document().annotationCount(), 5);
    redo->trigger();
    QCOMPARE(window.document().annotationCount(), 6);

    window.activateWindow();
    window.setFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier);
    QVERIFY2(canvas->isFitToWindow(), "Ctrl+0 did not fit the view");
    QVERIFY(qAbs(canvas->zoomPercent() - 75.0) < 1.0);

    QTest::keyClick(&window, Qt::Key_1, Qt::ControlModifier);
    QVERIFY2(qAbs(canvas->zoomPercent() - 100.0) < 1e-6, "Ctrl+1 did not reach 100%");

    QTest::keyClick(&window, Qt::Key_Equal, Qt::ControlModifier);
    QVERIFY2(qAbs(canvas->zoomPercent() - 125.0) < 1e-6, "Ctrl+= did not zoom in");
    QTest::keyClick(&window, Qt::Key_Minus, Qt::ControlModifier);
    QVERIFY2(qAbs(canvas->zoomPercent() - 100.0) < 1e-6, "Ctrl+- did not zoom out");
}

#ifdef Q_OS_WIN
extern int runWindowCaptureTests(int argc, char **argv);
extern int runCaptureResourceTests(int argc, char **argv);
#endif
extern int runMcpStdioTests(int argc, char **argv);

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    int status = 0;
    {
        BugshotTests tests;
        status |= QTest::qExec(&tests, argc, argv);
    }
#ifdef Q_OS_WIN
    status |= runWindowCaptureTests(argc, argv);
    status |= runCaptureResourceTests(argc, argv);
#endif
    status |= runMcpStdioTests(argc, argv);
    return status;
}

#include "test_bugshot.moc"
