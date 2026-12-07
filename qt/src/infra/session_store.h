#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QSize>
#include <QString>
#include <QVector>

class QImage;

namespace bugshot {
class Document;
}

namespace bugshot::infra {

// QStandardPaths::AppDataLocation is derived from the application name, so the
// GUI and bugshot_mcp must use the same value to share one sessions directory.
inline constexpr char kApplicationName[] = "Bugshot";

QString sessionsRootPath();
QString sessionsRoot();
QString imageSha256(const QImage &image);

QJsonObject documentToJson(const Document &document, const QString &source,
                           const QDateTime &createdAt);
QString documentToMarkdown(const Document &document, const QString &source,
                           const QDateTime &createdAt, const QString &imageFileName);

struct SessionEntry {
    QString directory;
    QString name;
    QString title;
    QDateTime capturedAt;
    QSize imageSize;
    int markCount = 0;
    bool corrupt = false;
    QString error;
    QString imagePath;
};

// Lists immediate subdirectories of root, newest first. A folder whose
// session.json cannot be read is kept and marked corrupt so it can be removed.
QVector<SessionEntry> listSessions(const QString &root, QString *error = nullptr);

// Deletes one immediate child directory of root after re-resolving both paths.
bool deleteSession(const QString &root, const QString &directory, QString *error = nullptr);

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
