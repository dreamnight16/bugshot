#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>

class QImage;

namespace bugshot {
class Document;
}

namespace bugshot::infra {

QString sessionsRoot();
QString imageSha256(const QImage &image);

QJsonObject documentToJson(const Document &document, const QString &source,
                           const QDateTime &createdAt);
QString documentToMarkdown(const Document &document, const QString &source,
                           const QDateTime &createdAt, const QString &imageFileName);

// Writes capture.png and session.json into directory, replacing existing files.
bool saveSessionTo(const Document &document, const QString &directory, const QString &source,
                   QString *error = nullptr);
bool loadSession(const QString &directory, Document *document, QString *source,
                 QString *error = nullptr);

// Allocates a fresh directory under sessionsRoot().
bool saveSession(const Document &document, const QString &source, QString *savedDirectory,
                 QString *error = nullptr);
bool loadLatest(Document *document, QString *source, QString *error = nullptr);

// Writes base.png, base.md and base.json into directory.
bool saveBundle(const Document &document, const QString &directory, const QString &baseName,
                const QString &source, QString *error = nullptr);

} // namespace bugshot::infra
