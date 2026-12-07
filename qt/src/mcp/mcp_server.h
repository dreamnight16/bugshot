#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

namespace bugshot::mcp {

class McpServer {
public:
    static constexpr int kMaxMessageBytes = 1024 * 1024;

    explicit McpServer(QString sessionsRoot);

    // Processes one complete JSON-RPC message. Returns an empty byte array for
    // notifications; otherwise the response is compact JSON without a newline.
    QByteArray handleMessage(const QByteArray &message) const;

    static QByteArray makeErrorResponse(const QJsonValue &id, int code, const QString &message);
    static QByteArray makeOversizeResponse();

private:
    QString sessionsRoot_;
};

} // namespace bugshot::mcp
