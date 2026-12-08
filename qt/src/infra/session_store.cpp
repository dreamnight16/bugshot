#include "infra/session_store.h"

#include "core/annotation.h"
#include "core/document.h"

#include <QBuffer>
#include <QByteArrayView>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <functional>

namespace bugshot::infra {
namespace {

QString displayType(AnnotationType type)
{
    switch (type) {
    case AnnotationType::Arrow:
        return QStringLiteral("Arrow");
    case AnnotationType::Rectangle:
        return QStringLiteral("Rectangle");
    case AnnotationType::Freehand:
        return QStringLiteral("Freehand");
    case AnnotationType::Pin:
        return QStringLiteral("Pin");
    case AnnotationType::Redaction:
        return QStringLiteral("Redaction");
    }
    return QStringLiteral("Mark");
}

QString oneLine(QString text)
{
    text.replace(QLatin1Char('\r'), QLatin1Char(' '));
    text.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return text.trimmed();
}

QJsonArray boundsToJson(const QRect &rect)
{
    return QJsonArray{rect.x(), rect.y(), rect.width(), rect.height()};
}

QRect boundsFromJson(const QJsonValue &value)
{
    const QJsonArray parts = value.toArray();
    if (parts.size() != 4)
        return {};
    return QRect(parts.at(0).toInt(), parts.at(1).toInt(), parts.at(2).toInt(),
                 parts.at(3).toInt());
}

QJsonObject uiaNodeToJson(const UiaNode &node)
{
    QJsonObject item;
    item.insert("name", node.name.left(4096));
    item.insert("controlType", node.controlType.left(256));
    item.insert("automationId", node.automationId.left(1024));
    item.insert("className", node.className.left(1024));
    item.insert("bounds", boundsToJson(node.bounds));
    QJsonArray children;
    for (const UiaNode &child : node.children)
        children.append(uiaNodeToJson(child));
    if (!children.isEmpty())
        item.insert("children", children);
    return item;
}

bool parseUiaNode(const QJsonObject &object, UiaNode *node, int depth, int *budget, QString *error)
{
    if (depth > 8 || *budget <= 0) {
        if (error)
            *error = QStringLiteral("UI Automation tree is too deep or too large.");
        return false;
    }
    --(*budget);
    node->name = object.value("name").toString().left(4096);
    node->controlType = object.value("controlType").toString().left(256);
    node->automationId = object.value("automationId").toString().left(1024);
    node->className = object.value("className").toString().left(1024);
    node->bounds = boundsFromJson(object.value("bounds"));
    const QJsonArray children = object.value("children").toArray();
    for (const QJsonValue &value : children) {
        UiaNode child;
        if (!parseUiaNode(value.toObject(), &child, depth + 1, budget, error))
            return false;
        node->children.push_back(std::move(child));
    }
    return true;
}

QJsonObject uiaSnapshotToJson(const UiaSnapshot &snapshot)
{
    QJsonObject automation;
    automation.insert("windowTitle", snapshot.windowTitle.left(1024));
    automation.insert("windowBounds", boundsToJson(snapshot.windowBounds));
    automation.insert("elapsedMs", static_cast<double>(snapshot.elapsedMs));
    automation.insert("truncated", snapshot.truncated);
    QJsonArray roots;
    for (const UiaNode &root : snapshot.roots)
        roots.append(uiaNodeToJson(root));
    automation.insert("roots", roots);
    return automation;
}

bool uiaSnapshotFromJson(const QJsonValue &value, UiaSnapshot *snapshot, QString *error)
{
    if (!value.isObject())
        return true;
    const QJsonObject automation = value.toObject();
    snapshot->windowTitle = automation.value("windowTitle").toString().left(1024);
    snapshot->windowBounds = boundsFromJson(automation.value("windowBounds"));
    snapshot->elapsedMs = static_cast<qint64>(automation.value("elapsedMs").toDouble());
    snapshot->truncated = automation.value("truncated").toBool();
    int budget = 2000;
    const QJsonArray roots = automation.value("roots").toArray();
    for (const QJsonValue &rootValue : roots) {
        UiaNode node;
        if (!parseUiaNode(rootValue.toObject(), &node, 1, &budget, error))
            return false;
        snapshot->roots.push_back(std::move(node));
    }
    snapshot->available = true;
    return true;
}

bool writeBytes(const QString &path, const QByteArray &bytes, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Cannot open %1: %2").arg(path, file.errorString());
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        if (error)
            *error = QStringLiteral("Short write to %1: %2").arg(path, file.errorString());
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("Cannot save %1: %2").arg(path, file.errorString());
        return false;
    }
    return true;
}

bool writePng(const QImage &image, const QString &path, QString *error)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        if (error)
            *error = QStringLiteral("Could not encode the capture as PNG.");
        return false;
    }
    return writeBytes(path, bytes, error);
}

bool writeText(const QString &path, const QString &text, QString *error)
{
    return writeBytes(path, text.toUtf8(), error);
}

bool parseAnnotation(const QJsonObject &object, const QSize &imageSize, Annotation *annotation,
                     QString *error)
{
    bool typeOk = false;
    const AnnotationType type = annotationTypeFromName(object.value("type").toString(), &typeOk);
    if (!typeOk) {
        if (error)
            *error = QStringLiteral("Unknown annotation type.");
        return false;
    }

    annotation->type = type;
    annotation->comment = object.value("comment").toString().left(2000);
    annotation->number = std::max(0, object.value("number").toInt());
    annotation->width = std::clamp(object.value("width").toDouble(3.0), 0.5, 40.0);

    const QString colorName = object.value("color").toString();
    const QColor color(colorName);
    annotation->color = color.isValid() ? color : defaultColorFor(type);

    const QUuid id(object.value("id").toString());
    if (!id.isNull())
        annotation->id = id;

    const QJsonArray points = object.value("points").toArray();
    if (points.isEmpty()) {
        if (error)
            *error = QStringLiteral("Annotation has no points.");
        return false;
    }
    for (const QJsonValue &value : points) {
        const QJsonArray pair = value.toArray();
        if (pair.size() != 2) {
            if (error)
                *error = QStringLiteral("Annotation point is not a pair.");
            return false;
        }
        const double x = pair.at(0).toDouble();
        const double y = pair.at(1).toDouble();
        if (!std::isfinite(x) || !std::isfinite(y) || x < -1.0 || y < -1.0
            || x > imageSize.width() + 1.0 || y > imageSize.height() + 1.0) {
            if (error)
                *error = QStringLiteral("Annotation point is outside the image.");
            return false;
        }
        annotation->points.append(QPointF(x, y));
    }
    return true;
}

QDateTime parseCreatedAt(const QString &text)
{
    QDateTime createdAt = QDateTime::fromString(text, Qt::ISODateWithMs);
    if (!createdAt.isValid())
        createdAt = QDateTime::fromString(text, Qt::ISODate);
    return createdAt;
}

QString safeImagePath(const QString &directory, const QString &imageFile, QString *error)
{
    if (imageFile.isEmpty() || QDir::isAbsolutePath(imageFile)
        || imageFile.contains(QStringLiteral(".."))) {
        if (error)
            *error = QStringLiteral("Session image path escapes its directory.");
        return {};
    }
    const QString imagePath = QDir(directory).filePath(imageFile);
    const QFileInfo imageInfoFile(imagePath);
    const QString canonicalDirectory = QFileInfo(directory).canonicalFilePath();
    const QString canonicalImage = imageInfoFile.canonicalFilePath();
    if (canonicalDirectory.isEmpty() || canonicalImage.isEmpty()) {
        if (error)
            *error = QStringLiteral("Capture.png is missing.");
        return {};
    }
    const QString relative = QDir(canonicalDirectory).relativeFilePath(canonicalImage);
    if (relative.startsWith(QStringLiteral("..")) || QDir::isAbsolutePath(relative)) {
        if (error)
            *error = QStringLiteral("Session image path escapes its directory.");
        return {};
    }
    return canonicalImage;
}

bool samePath(const QString &left, const QString &right)
{
#ifdef Q_OS_WIN
    return QString::compare(QDir::cleanPath(left), QDir::cleanPath(right), Qt::CaseInsensitive) == 0;
#else
    return QString::compare(QDir::cleanPath(left), QDir::cleanPath(right), Qt::CaseSensitive) == 0;
#endif
}

QString entryTitle(const QString &source, const QString &fallback)
{
    QString title = source.simplified();
    if (title.isEmpty())
        title = fallback;
    if (title.size() > 96)
        title = title.left(95) + QChar(0x2026);
    return title;
}

} // namespace

QString sessionsRootPath()
{
    // Test-only seam: the DSH sandbox denies writes under AppData (see
    // docs/DNDL-DECISIONS.md), so tests that exercise the real save path point
    // the root at an inherited-ACL scratch directory. Guarded by Qt's test mode
    // so a non-test process behaves exactly as before.
    if (QStandardPaths::isTestModeEnabled()) {
        const QByteArray overrideRoot = qgetenv("BUGSHOT_TEST_SESSIONS_ROOT");
        if (!overrideRoot.isEmpty())
            return QString::fromLocal8Bit(overrideRoot);
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/sessions");
}

QString sessionsRoot()
{
    const QString root = sessionsRootPath();
    QDir().mkpath(root);
    return root;
}

QString imageSha256(const QImage &image)
{
    const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (int row = 0; row < rgba.height(); ++row) {
        hash.addData(QByteArrayView(reinterpret_cast<const char *>(rgba.constScanLine(row)),
                                    static_cast<qsizetype>(rgba.width()) * 4));
    }
    return QString::fromLatin1(hash.result().toHex());
}

QJsonObject documentToJson(const Document &document, const QString &source,
                           const QDateTime &createdAt)
{
    QJsonObject root;
    root.insert("schemaVersion", 1);
    root.insert("app", QStringLiteral("bugshot-qt"));
    root.insert("appVersion", QStringLiteral(BUGSHOT_VERSION));
    root.insert("createdAt", createdAt.toString(Qt::ISODateWithMs));
    root.insert("source", source);

    QJsonObject image;
    image.insert("width", document.image().width());
    image.insert("height", document.image().height());
    image.insert("sha256", imageSha256(document.image()));
    root.insert("image", image);

    QJsonArray annotations;
    for (const Annotation &annotation : document.annotations()) {
        QJsonObject item;
        item.insert("id", annotation.id.toString(QUuid::WithoutBraces));
        item.insert("type", annotationTypeName(annotation.type));
        item.insert("color", annotation.color.name(QColor::HexRgb));
        item.insert("width", annotation.width);
        item.insert("comment", annotation.comment);
        item.insert("number", annotation.number);
        QJsonArray points;
        for (const QPointF &point : annotation.points)
            points.append(QJsonArray{point.x(), point.y()});
        item.insert("points", points);
        annotations.append(item);
    }
    root.insert("annotations", annotations);
    if (document.uiaSnapshot().available)
        root.insert("automation", uiaSnapshotToJson(document.uiaSnapshot()));
    return root;
}

QString documentToMarkdown(const Document &document, const QString &source,
                           const QDateTime &createdAt, const QString &imageFileName)
{
    QString markdown;
    markdown += QStringLiteral("# Bugshot capture\n\n");
    markdown += QStringLiteral("- Source: %1\n").arg(oneLine(source));
    markdown += QStringLiteral("- Captured: %1\n").arg(createdAt.toString(Qt::ISODate));
    markdown += QStringLiteral("- Size: %1 x %2\n").arg(document.image().width()).arg(document.image().height());
    if (!imageFileName.isEmpty())
        markdown += QStringLiteral("- Image: [%1](%1)\n").arg(imageFileName);
    markdown += QStringLiteral("- Marks: %1\n\n").arg(document.annotationCount());

    const QList<Annotation> &annotations = document.annotations();
    for (int i = 0; i < annotations.size(); ++i) {
        const Annotation &annotation = annotations.at(i);
        const QString heading = annotation.type == AnnotationType::Pin
                                    ? QStringLiteral("Pin %1").arg(annotation.number)
                                    : QStringLiteral("%1 %2").arg(displayType(annotation.type)).arg(i + 1);
        markdown += QStringLiteral("## %1\n\n").arg(heading);
        markdown += QStringLiteral("- Type: %1\n").arg(annotationTypeName(annotation.type));
        QStringList points;
        for (const QPointF &point : annotation.points)
            points.append(QStringLiteral("(%1, %2)").arg(qRound(point.x())).arg(qRound(point.y())));
        markdown += QStringLiteral("- Points: %1\n").arg(points.join(QStringLiteral(", ")));
        if (!annotation.comment.trimmed().isEmpty())
            markdown += QStringLiteral("- Note: %1\n").arg(oneLine(annotation.comment));
        markdown += QLatin1Char('\n');
    }

    const UiaSnapshot &uia = document.uiaSnapshot();
    if (uia.available) {
        markdown += QStringLiteral("## UI Automation\n\n");
        markdown += QStringLiteral("- Window: %1\n").arg(oneLine(uia.windowTitle));
        markdown += QStringLiteral("- Window bounds: %1, %2, %3 x %4\n")
                        .arg(uia.windowBounds.x())
                        .arg(uia.windowBounds.y())
                        .arg(uia.windowBounds.width())
                        .arg(uia.windowBounds.height());
        markdown += QStringLiteral("- Probe time: %1 ms\n").arg(uia.elapsedMs);
        if (uia.truncated)
            markdown += QStringLiteral("- Truncated: the tree exceeded the probe limits\n");
        markdown += QLatin1Char('\n');
        std::function<void(const std::vector<UiaNode> &, int)> appendNodes =
            [&](const std::vector<UiaNode> &nodes, int depth) {
                for (const UiaNode &node : nodes) {
                    QString label = QStringLiteral("%1 \"%2\"")
                                        .arg(node.controlType, oneLine(node.name));
                    if (!node.automationId.isEmpty())
                        label += QStringLiteral(" #%1").arg(node.automationId);
                    markdown += QString(depth * 2, QLatin1Char(' '))
                                + QStringLiteral("- %1 [%2, %3, %4 x %5]\n")
                                      .arg(label)
                                      .arg(node.bounds.x())
                                      .arg(node.bounds.y())
                                      .arg(node.bounds.width())
                                      .arg(node.bounds.height());
                    appendNodes(node.children, depth + 1);
                }
            };
        appendNodes(uia.roots, 0);
        markdown += QLatin1Char('\n');
    }
    return markdown;
}

bool saveSessionTo(const Document &document, const QString &directory, const QString &source,
                   QString *error)
{
    if (!document.hasImage()) {
        if (error)
            *error = QStringLiteral("There is no capture to save.");
        return false;
    }
    if (!QDir().mkpath(directory)) {
        if (error)
            *error = QStringLiteral("Could not create %1.").arg(directory);
        return false;
    }

    QDir dir(directory);
    if (!writePng(document.image(), dir.filePath(QStringLiteral("capture.png")), error))
        return false;

    const QDateTime createdAt = document.createdAt().isValid()
                                  ? document.createdAt()
                                  : QDateTime::currentDateTime();
    QJsonObject manifest = documentToJson(document, source, createdAt);
    manifest.insert("imageFile", QStringLiteral("capture.png"));
    const QString json = QString::fromUtf8(QJsonDocument(manifest).toJson(QJsonDocument::Indented));
    return writeText(dir.filePath(QStringLiteral("session.json")), json, error);
}

bool loadSession(const QString &directory, Document *document, QString *source, QString *error)
{
    if (!document) {
        if (error)
            *error = QStringLiteral("No document supplied.");
        return false;
    }

    QDir dir(directory);
    QFile manifestFile(dir.filePath(QStringLiteral("session.json")));
    if (!manifestFile.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Cannot open session.json: %1").arg(manifestFile.errorString());
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument json = QJsonDocument::fromJson(manifestFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !json.isObject()) {
        if (error)
            *error = QStringLiteral("Invalid session.json at byte %1: %2")
                         .arg(parseError.offset)
                         .arg(parseError.errorString());
        return false;
    }

    const QJsonObject root = json.object();
    if (root.value("schemaVersion").toInt() != 1) {
        if (error)
            *error = QStringLiteral("Unsupported session schema.");
        return false;
    }

    QDateTime createdAt = parseCreatedAt(root.value("createdAt").toString());

    const QJsonObject imageInfo = root.value("image").toObject();
    const QString imageFile = root.value("imageFile").toString(QStringLiteral("capture.png"));
    const QString imagePath = safeImagePath(directory, imageFile, error);
    if (imagePath.isEmpty())
        return false;

    QImage image(imagePath);
    if (image.isNull()) {
        if (error)
            *error = QStringLiteral("Cannot read capture.png.");
        return false;
    }
    if (image.width() != imageInfo.value("width").toInt()
        || image.height() != imageInfo.value("height").toInt()) {
        if (error)
            *error = QStringLiteral("Capture dimensions do not match session.json.");
        return false;
    }
    const QString expectedHash = imageInfo.value("sha256").toString();
    if (!expectedHash.isEmpty() && imageSha256(image) != expectedHash) {
        if (error)
            *error = QStringLiteral("Capture data does not match its recorded hash.");
        return false;
    }

    QList<Annotation> annotations;
    const QJsonArray items = root.value("annotations").toArray();
    for (int i = 0; i < items.size(); ++i) {
        Annotation annotation;
        if (!parseAnnotation(items.at(i).toObject(), image.size(), &annotation, error)) {
            if (error)
                *error = QStringLiteral("Annotation %1: %2").arg(i + 1).arg(*error);
            return false;
        }
        annotations.append(annotation);
    }

    UiaSnapshot uia;
    if (!uiaSnapshotFromJson(root.value("automation"), &uia, error))
        return false;

    document->setImage(image);
    if (createdAt.isValid())
        document->setCreatedAt(createdAt);
    for (const Annotation &annotation : annotations)
        document->addAnnotation(annotation);
    if (uia.available)
        document->setUiaSnapshot(uia);
    if (source)
        *source = root.value("source").toString();
    return true;
}

QVector<SessionEntry> listSessions(const QString &root, QString *error)
{
    QVector<SessionEntry> result;
    QDir rootDir(root);
    if (!rootDir.exists())
        return result;

    const QFileInfoList folders = rootDir.entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name);
    for (const QFileInfo &folder : folders) {
        SessionEntry entry;
        entry.directory = folder.absoluteFilePath();
        entry.name = folder.fileName();
        entry.title = entry.name;
        entry.capturedAt = folder.lastModified();

        const auto markCorrupt = [&entry](const QString &why) {
            entry.corrupt = true;
            entry.error = why;
            entry.imagePath.clear();
            entry.imageSize = {};
            entry.markCount = 0;
        };

        const QString manifestPath = folder.absoluteFilePath() + QStringLiteral("/session.json");
        const QFileInfo manifestInfo(manifestPath);
        if (!manifestInfo.exists() || manifestInfo.size() > 2 * 1024 * 1024) {
            markCorrupt(QStringLiteral("session.json is missing or too large."));
            result.append(entry);
            continue;
        }
        QFile manifestFile(manifestPath);
        if (!manifestFile.open(QIODevice::ReadOnly)) {
            markCorrupt(QStringLiteral("Cannot open session.json: %1").arg(manifestFile.errorString()));
            result.append(entry);
            continue;
        }
        QJsonParseError parseError{};
        const QJsonDocument document = QJsonDocument::fromJson(manifestFile.readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            markCorrupt(QStringLiteral("Invalid session.json at byte %1: %2")
                            .arg(parseError.offset)
                            .arg(parseError.errorString()));
            result.append(entry);
            continue;
        }
        const QJsonObject object = document.object();
        if (object.value("schemaVersion").toInt() != 1) {
            markCorrupt(QStringLiteral("Unsupported session schema."));
            result.append(entry);
            continue;
        }

        const QJsonObject imageInfo = object.value("image").toObject();
        const QSize declaredSize(imageInfo.value("width").toInt(), imageInfo.value("height").toInt());
        if (!declaredSize.isValid()) {
            markCorrupt(QStringLiteral("Session image dimensions are missing."));
            result.append(entry);
            continue;
        }
        const QString imageFile = object.value("imageFile").toString(QStringLiteral("capture.png"));
        QString pathError;
        const QString imagePath = safeImagePath(entry.directory, imageFile, &pathError);
        if (imagePath.isEmpty()) {
            markCorrupt(pathError);
            result.append(entry);
            continue;
        }
        QImageReader reader(imagePath);
        const QSize actualSize = reader.size();
        if (!actualSize.isValid() || actualSize != declaredSize) {
            markCorrupt(QStringLiteral("capture.png is missing or has the wrong dimensions."));
            result.append(entry);
            continue;
        }

        const QDateTime capturedAt = parseCreatedAt(object.value("createdAt").toString());
        entry.capturedAt = capturedAt.isValid() ? capturedAt : folder.lastModified();
        entry.title = entryTitle(object.value("source").toString(), entry.name);
        entry.imageSize = actualSize;
        entry.markCount = object.value("annotations").toArray().size();
        entry.imagePath = imagePath;
        result.append(entry);
    }

    std::stable_sort(result.begin(), result.end(), [](const SessionEntry &left,
                                                     const SessionEntry &right) {
        if (left.corrupt != right.corrupt)
            return !left.corrupt;
        if (left.capturedAt != right.capturedAt)
            return left.capturedAt > right.capturedAt;
        return left.name < right.name;
    });
    Q_UNUSED(error);
    return result;
}

bool deleteSession(const QString &root, const QString &directory, QString *error)
{
    if (root.isEmpty() || directory.isEmpty()) {
        if (error)
            *error = QStringLiteral("No session directory supplied.");
        return false;
    }

    const QFileInfo rootInfo(root);
    if (!rootInfo.exists() || !rootInfo.isDir()) {
        if (error)
            *error = QStringLiteral("The sessions root does not exist.");
        return false;
    }
    const QString canonicalRoot = rootInfo.canonicalFilePath();
    if (canonicalRoot.isEmpty()) {
        if (error)
            *error = QStringLiteral("The sessions root cannot be resolved.");
        return false;
    }

    // Reject lexical traversal even when it resolves back inside the root: a
    // path such as "newer/../older" names a different folder than its first
    // component, so accepting it would make the selected row misleading.
    QString normalized = directory;
    normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    const QStringList parts = normalized.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.contains(QStringLiteral("..")) || parts.contains(QStringLiteral("."))) {
        if (error)
            *error = QStringLiteral("The folder is outside the sessions root.");
        return false;
    }

    const QFileInfo selectedInfo(directory);
    if (!selectedInfo.exists() || !selectedInfo.isDir()) {
        if (error)
            *error = QStringLiteral("The session folder does not exist.");
        return false;
    }
    if (selectedInfo.isSymLink()) {
        if (error)
            *error = QStringLiteral("Refusing to delete a linked folder.");
        return false;
    }

    const QDir rootDir(canonicalRoot);
    const QString relative = rootDir.relativeFilePath(selectedInfo.absoluteFilePath());
    if (relative.isEmpty() || relative == QStringLiteral(".") || relative.startsWith(QStringLiteral(".."))
        || QDir::isAbsolutePath(relative) || relative.contains(QLatin1Char('/'))
        || relative.contains(QLatin1Char('\\'))) {
        if (error)
            *error = QStringLiteral("The folder is outside the sessions root.");
        return false;
    }

    const QString canonicalSelected = selectedInfo.canonicalFilePath();
    if (canonicalSelected.isEmpty()) {
        if (error)
            *error = QStringLiteral("The session folder cannot be resolved.");
        return false;
    }
    const QFileInfo resolved(canonicalSelected);
    if (!resolved.isDir() || !samePath(resolved.absolutePath(), canonicalRoot)) {
        if (error)
            *error = QStringLiteral("The folder is outside the sessions root.");
        return false;
    }

    QDir target(canonicalSelected);
    if (!target.removeRecursively()) {
        if (error)
            *error = QStringLiteral("Could not remove %1.").arg(resolved.fileName());
        return false;
    }
    return true;
}

bool saveSession(const Document &document, const QString &source, QString *savedDirectory,
                 QString *error)
{
    const QString directory = sessionsRoot() + QLatin1Char('/')
                              + QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!saveSessionTo(document, directory, source, error))
        return false;
    if (savedDirectory)
        *savedDirectory = directory;
    return true;
}

bool loadLatest(Document *document, QString *source, QString *error)
{
    QDir root(sessionsRoot());
    QFileInfoList entries = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Time);
    if (entries.isEmpty()) {
        if (error)
            *error = QStringLiteral("No saved sessions yet.");
        return false;
    }

    QString lastError = QStringLiteral("No readable session found.");
    for (const QFileInfo &entry : entries) {
        if (loadSession(entry.absoluteFilePath(), document, source, &lastError))
            return true;
    }
    if (error)
        *error = lastError;
    return false;
}

bool saveBundle(const Document &document, const QString &directory, const QString &baseName,
                const QString &source, QString *error)
{
    if (!document.hasImage()) {
        if (error)
            *error = QStringLiteral("There is no capture to export.");
        return false;
    }

    QString base = baseName;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")), QStringLiteral("-"));
    base.remove(QRegularExpression(QStringLiteral("^[.-]+")));
    if (base.isEmpty())
        base = QStringLiteral("bugshot-capture");

    if (!QDir().mkpath(directory)) {
        if (error)
            *error = QStringLiteral("Could not create %1.").arg(directory);
        return false;
    }

    QDir dir(directory);
    const QDateTime createdAt = document.createdAt().isValid()
                                  ? document.createdAt()
                                  : QDateTime::currentDateTime();
    const QString pngName = base + QStringLiteral(".png");
    if (!writePng(document.image(), dir.filePath(pngName), error))
        return false;
    if (!writeText(dir.filePath(base + QStringLiteral(".md")),
                   documentToMarkdown(document, source, createdAt, pngName), error))
        return false;
    QJsonObject manifest = documentToJson(document, source, createdAt);
    manifest.insert(QStringLiteral("imageFile"), pngName);
    if (!writeText(dir.filePath(base + QStringLiteral(".json")),
                   QString::fromUtf8(QJsonDocument(manifest).toJson(QJsonDocument::Indented)),
                   error))
        return false;
    return true;
}

} // namespace bugshot::infra
