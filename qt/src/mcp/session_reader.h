#pragma once

#include <QJsonObject>
#include <QString>

namespace bugshot::mcp {

// Read-only view over the sessions written by infra::saveSessionTo(). The
// returned objects are MCP structuredContent; errors never contain absolute
// paths, so a caller cannot use them to probe the filesystem.
bool listSessions(const QString &root, QJsonObject *result, QString *error);
bool readSession(const QString &root, const QString &id, QJsonObject *result, QString *error);
bool readAnnotations(const QString &root, const QString &id, QJsonObject *result, QString *error);

} // namespace bugshot::mcp
