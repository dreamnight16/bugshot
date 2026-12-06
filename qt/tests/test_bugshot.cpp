#include "core/annotation_renderer.h"
#include "core/annotation.h"
#include "core/commands.h"
#include "core/document.h"
#include "core/geometry.h"
#include "infra/session_store.h"
#include "ui/capture_overlay.h"
#include "ui/main_window.h"
#ifdef Q_OS_WIN
#include "platform/win/screen_capture.h"
#endif

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineF>
#include <QPainter>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUndoStack>
#include <QtTest/QtTest>

using namespace bugshot;

namespace {

QImage blankImage(const QSize &size, const QColor &color = QColor(QStringLiteral("#F6EEDB")))
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(color);
    return image;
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
    void sessionRejectsTamperedHash();
    void sessionRejectsEscapingImage();
    void bundleWritesAllArtifacts();
    void desktopCaptureProducesFrame();
    void regionOverlayCropsPhysicalPixels();
    void mainWindowSavesDemoSession();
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

QTEST_MAIN(BugshotTests)
#include "test_bugshot.moc"