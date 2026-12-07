#include "mcp/session_reader.h"

#include "infra/session_store.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSize>

#include <algorithm>

namespace bugshot::mcp {
namespace {

constexpr int kMaxSessions = 200;
constexpr qint64 kMaxManifestBytes = 512 * 1024;
constexpr qint64 kMaxImageBytes = 32 * 1024 * 1024;
constexpr int kMaxImageDimension = 16384;
constexpr qint64 kMaxImagePixels = 64LL * 1024 * 1024;

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}

bool safeSessionId(const QString &id)
{
    static const QRegularExpression pattern(
        QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$"));
    return pattern.match(id).hasMatch() && !id.endsWith(QLatin1Char('.'));
}

bool safeImageFile(const QString &file)
{
    if (file.isEmpty() || file.size() > 255 || file == QStringLiteral(".")
        || file == QStringLiteral("..") || file.contains(QLatin1Char('/'))
        || file.contains(QLatin1Char('\\')) || file.contains(QLatin1Char(':'))
        || file.contains(QStringLiteral("..")) || QDir::isAbsolutePath(file)) {
        return false;
    }
    return QFileInfo(file).fileName() == file;
}

bool isSha256(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-fA-F]{64}$"));
    return pattern.match(text).hasMatch();
}

// Returns the canonical directory only when it is a direct child of the
// canonical sessions root and is a real directory, not a reparse point. This
// also rejects a name that resolves through a junction to a different path.
bool resolveSessionDirectory(const QString &root, const QString &id, QString *sessionDir,
                             QString *error)
{
    if (!safeSessionId(id)) {
        setError(error, QStringLiteral("Invalid session id."));
        return false;
    }

    const QFileInfo rootInfo(root);
    if (!rootInfo.exists() || !rootInfo.isDir()) {
        setError(error, QStringLiteral("Sessions directory is unavailable."));
        return false;
    }
    const QString canonicalRoot = rootInfo.canonicalFilePath();
    if (canonicalRoot.isEmpty()) {
        setError(error, QStringLiteral("Sessions directory is unavailable."));
        return false;
    }

    const QDir rootDir(root);
    const QFileInfo candidate(rootDir.filePath(id));
    if (!candidate.exists() || !candidate.isDir() || candidate.isSymLink()
        || candidate.isJunction()) {
        setError(error, QStringLiteral("Session not found."));
        return false;
    }
    const QString canonicalCandidate = candidate.canonicalFilePath();
    if (canonicalCandidate.isEmpty()
        || QDir(canonicalRoot).relativeFilePath(canonicalCandidate) != id) {
        setError(error, QStringLiteral("Session path escapes the sessions directory."));
        return false;
    }

    *sessionDir = canonicalCandidate;
    return true;
}

bool readManifest(const QString &sessionDir, QJsonObject *manifest, QString *error)
{
    const QString path = QDir(sessionDir).filePath(QStringLiteral("session.json"));
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile() || info.isSymLink() || info.isJunction()) {
        setError(error, QStringLiteral("Session manifest is missing or unsafe."));
        return false;
    }
    if (info.size() < 0 || info.size() > kMaxManifestBytes) {
        setError(error, QStringLiteral("Session manifest is too large."));
        return false;
    }
    const QString canonicalManifest = info.canonicalFilePath();
    if (canonicalManifest.isEmpty()
        || QDir(sessionDir).relativeFilePath(canonicalManifest) != QStringLiteral("session.json")) {
        setError(error, QStringLiteral("Session manifest is missing or unsafe."));
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Session manifest cannot be read."));
        return false;
    }
    const QByteArray bytes = file.readAll();
    if (bytes.size() != info.size()) {
        setError(error, QStringLiteral("Session manifest cannot be read."));
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument json = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !json.isObject()) {
        setError(error, QStringLiteral("Session manifest is not valid JSON."));
        return false;
    }

    const QJsonObject root = json.object();
    if (root.value(QStringLiteral("schemaVersion")).toInt() != 1) {
        setError(error, QStringLiteral("Unsupported session schema."));
        return false;
    }
    if (!root.value(QStringLiteral("annotations")).isArray()) {
        setError(error, QStringLiteral("Session annotations are invalid."));
        return false;
    }

    const QJsonValue imageValue = root.value(QStringLiteral("image"));
    if (!imageValue.isObject()) {
        setError(error, QStringLiteral("Session image metadata is missing."));
        return false;
    }
    const QJsonObject image = imageValue.toObject();
    const int width = image.value(QStringLiteral("width")).toInt();
    const int height = image.value(QStringLiteral("height")).toInt();
    const qint64 pixels = static_cast<qint64>(width) * height;
    if (width <= 0 || height <= 0 || width > kMaxImageDimension || height > kMaxImageDimension
        || pixels > kMaxImagePixels) {
        setError(error, QStringLiteral("Session image dimensions are invalid."));
        return false;
    }
    if (!isSha256(image.value(QStringLiteral("sha256")).toString())) {
        setError(error, QStringLiteral("Session image hash is missing or invalid."));
        return false;
    }

    const QString createdAt = root.value(QStringLiteral("createdAt")).toString();
    QDateTime timestamp = QDateTime::fromString(createdAt, Qt::ISODateWithMs);
    if (!timestamp.isValid())
        timestamp = QDateTime::fromString(createdAt, Qt::ISODate);
    if (!timestamp.isValid()) {
        setError(error, QStringLiteral("Session timestamp is invalid."));
        return false;
    }

    const QString imageFile =
        root.value(QStringLiteral("imageFile")).toString(QStringLiteral("capture.png"));
    if (!safeImageFile(imageFile)) {
        setError(error, QStringLiteral("Session image path escapes its directory."));
        return false;
    }

    *manifest = root;
    return true;
}

bool readImage(const QString &sessionDir, const QJsonObject &manifest, QJsonObject *imageResult,
               QString *error)
{
    const QString imageFile =
        manifest.value(QStringLiteral("imageFile")).toString(QStringLiteral("capture.png"));
    const QString imagePath = QDir(sessionDir).filePath(imageFile);
    const QFileInfo imageInfo(imagePath);
    if (!imageInfo.exists() || !imageInfo.isFile() || imageInfo.isSymLink()
        || imageInfo.isJunction()) {
        setError(error, QStringLiteral("Session image is missing or unsafe."));
        return false;
    }
    if (imageInfo.size() < 0 || imageInfo.size() > kMaxImageBytes) {
        setError(error, QStringLiteral("Session image is too large."));
        return false;
    }
    const QString canonicalImage = imageInfo.canonicalFilePath();
    if (canonicalImage.isEmpty()
        || QDir(sessionDir).relativeFilePath(canonicalImage) != imageFile) {
        setError(error, QStringLiteral("Session image is missing or unsafe."));
        return false;
    }

    QFile file(imagePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Session image cannot be read."));
        return false;
    }
    QByteArray bytes = file.readAll();
    if (bytes.size() != imageInfo.size()) {
        setError(error, QStringLiteral("Session image cannot be read."));
        return false;
    }

    const QJsonObject image = manifest.value(QStringLiteral("image")).toObject();
    const int declaredWidth = image.value(QStringLiteral("width")).toInt();
    const int declaredHeight = image.value(QStringLiteral("height")).toInt();
    const QString declaredHash = image.value(QStringLiteral("sha256")).toString();

    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    QImageReader::setAllocationLimit(512);
    const QSize size = reader.size();
    if (!size.isValid() || size.width() <= 0 || size.height() <= 0
        || size.width() > kMaxImageDimension || size.height() > kMaxImageDimension
        || static_cast<qint64>(size.width()) * size.height() > kMaxImagePixels) {
        setError(error, QStringLiteral("Session image dimensions are invalid."));
        return false;
    }
    if (size.width() != declaredWidth || size.height() != declaredHeight) {
        setError(error, QStringLiteral("Session image dimensions do not match session.json."));
        return false;
    }

    const QImage decoded = reader.read();
    if (decoded.isNull()) {
        setError(error, QStringLiteral("Session image cannot be decoded."));
        return false;
    }
    if (decoded.size() != QSize(declaredWidth, declaredHeight)) {
        setError(error, QStringLiteral("Session image dimensions do not match session.json."));
        return false;
    }

    const QString computedHash = infra::imageSha256(decoded);
    if (declaredHash.compare(computedHash, Qt::CaseInsensitive) != 0) {
        setError(error, QStringLiteral("Session image hash does not match session.json."));
        return false;
    }

    QJsonObject result;
    result.insert(QStringLiteral("file"), imageFile);
    result.insert(QStringLiteral("sizeBytes"), static_cast<double>(bytes.size()));
    result.insert(QStringLiteral("fileSha256"),
                  QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256)
                                          .toHex()));
    result.insert(QStringLiteral("declaredSha256"), declaredHash);
    result.insert(QStringLiteral("computedSha256"), computedHash);
    result.insert(QStringLiteral("hashMatches"), true);
    result.insert(QStringLiteral("width"), decoded.width());
    result.insert(QStringLiteral("height"), decoded.height());
    *imageResult = result;
    return true;
}

QJsonObject invalidSummary(const QString &id, const QString &error)
{
    QJsonObject item;
    item.insert(QStringLiteral("id"), id);
    item.insert(QStringLiteral("readable"), false);
    item.insert(QStringLiteral("error"), error);
    return item;
}

} // namespace

bool listSessions(const QString &root, QJsonObject *result, QString *error)
{
    QJsonArray sessions;
    const QFileInfo rootInfo(root);
    if (!rootInfo.exists()) {
        QJsonObject empty;
        empty.insert(QStringLiteral("sessions"), sessions);
        empty.insert(QStringLiteral("total"), 0);
        empty.insert(QStringLiteral("truncated"), false);
        *result = empty;
        return true;
    }
    if (!rootInfo.isDir()) {
        setError(error, QStringLiteral("Sessions directory is unavailable."));
        return false;
    }

    const QDir dir(root);
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    QStringList candidates;
    int total = 0;
    for (const QFileInfo &entry : entries) {
        if (entry.isSymLink() || entry.isJunction()
            || !safeSessionId(entry.fileName()))
            continue;
        ++total;
        if (candidates.size() < kMaxSessions)
            candidates.append(entry.fileName());
    }

    QList<QJsonObject> readable;
    QList<QJsonObject> unreadable;
    for (const QString &id : candidates) {
        QString sessionDir;
        QString manifestError;
        if (!resolveSessionDirectory(root, id, &sessionDir, &manifestError)) {
            unreadable.append(invalidSummary(id, manifestError));
            continue;
        }
        QJsonObject manifest;
        if (!readManifest(sessionDir, &manifest, &manifestError)) {
            unreadable.append(invalidSummary(id, manifestError));
            continue;
        }

        const QJsonObject image = manifest.value(QStringLiteral("image")).toObject();
        QJsonObject summary;
        summary.insert(QStringLiteral("id"), id);
        summary.insert(QStringLiteral("readable"), true);
        summary.insert(QStringLiteral("createdAt"),
                       manifest.value(QStringLiteral("createdAt")).toString());
        summary.insert(QStringLiteral("source"),
                       manifest.value(QStringLiteral("source")).toString());
        QJsonObject imageSummary;
        imageSummary.insert(QStringLiteral("width"),
                            image.value(QStringLiteral("width")).toInt());
        imageSummary.insert(QStringLiteral("height"),
                            image.value(QStringLiteral("height")).toInt());
        summary.insert(QStringLiteral("image"), imageSummary);
        summary.insert(QStringLiteral("annotationCount"),
                       static_cast<int>(manifest.value(QStringLiteral("annotations")).toArray().size()));
        summary.insert(QStringLiteral("hasAutomation"),
                       manifest.value(QStringLiteral("automation")).isObject());
        readable.append(summary);
    }

    std::sort(readable.begin(), readable.end(), [](const QJsonObject &a, const QJsonObject &b) {
        const QDateTime aTime = QDateTime::fromString(
            a.value(QStringLiteral("createdAt")).toString(), Qt::ISODateWithMs);
        const QDateTime bTime = QDateTime::fromString(
            b.value(QStringLiteral("createdAt")).toString(), Qt::ISODateWithMs);
        if (aTime != bTime)
            return aTime > bTime;
        return a.value(QStringLiteral("id")).toString()
               < b.value(QStringLiteral("id")).toString();
    });

    for (const QJsonObject &item : readable)
        sessions.append(item);
    for (const QJsonObject &item : unreadable)
        sessions.append(item);

    QJsonObject output;
    output.insert(QStringLiteral("sessions"), sessions);
    output.insert(QStringLiteral("total"), total);
    output.insert(QStringLiteral("truncated"), total > candidates.size());
    *result = output;
    return true;
}

bool readSession(const QString &root, const QString &id, QJsonObject *result, QString *error)
{
    QString sessionDir;
    if (!resolveSessionDirectory(root, id, &sessionDir, error))
        return false;

    QJsonObject manifest;
    if (!readManifest(sessionDir, &manifest, error))
        return false;

    QJsonObject image;
    if (!readImage(sessionDir, manifest, &image, error))
        return false;

    QJsonObject output;
    output.insert(QStringLiteral("id"), id);
    output.insert(QStringLiteral("manifest"), manifest);
    output.insert(QStringLiteral("image"), image);
    *result = output;
    return true;
}

bool readAnnotations(const QString &root, const QString &id, QJsonObject *result, QString *error)
{
    QString sessionDir;
    if (!resolveSessionDirectory(root, id, &sessionDir, error))
        return false;

    QJsonObject manifest;
    if (!readManifest(sessionDir, &manifest, error))
        return false;

    const QJsonArray annotations =
        manifest.value(QStringLiteral("annotations")).toArray();
    QJsonObject output;
    output.insert(QStringLiteral("id"), id);
    output.insert(QStringLiteral("annotations"), annotations);
    output.insert(QStringLiteral("count"), static_cast<int>(annotations.size()));
    *result = output;
    return true;
}

} // namespace bugshot::mcp
