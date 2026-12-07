#include "mcp/mcp_server.h"

#include "mcp/session_reader.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QStringList>

#include <utility>

namespace bugshot::mcp {
namespace {

constexpr const char *kLatestProtocolVersion = "2025-06-18";

QByteArray encodeObject(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QByteArray makeResult(const QJsonValue &id, const QJsonObject &result)
{
    QJsonObject root;
    root.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    root.insert(QStringLiteral("id"), id);
    root.insert(QStringLiteral("result"), result);
    return encodeObject(root);
}

QJsonObject initializeResult(const QJsonObject &params)
{
    QString protocolVersion = params.value(QStringLiteral("protocolVersion")).toString();
    static const QStringList supported{
        QStringLiteral("2024-11-05"),
        QStringLiteral("2025-03-26"),
        QStringLiteral("2025-06-18"),
    };
    if (!supported.contains(protocolVersion))
        protocolVersion = QString::fromLatin1(kLatestProtocolVersion);

    QJsonObject tools;
    tools.insert(QStringLiteral("listChanged"), false);
    QJsonObject capabilities;
    capabilities.insert(QStringLiteral("tools"), tools);

    QJsonObject serverInfo;
    serverInfo.insert(QStringLiteral("name"), QStringLiteral("bugshot_mcp"));
    serverInfo.insert(QStringLiteral("version"), QString::fromLatin1(BUGSHOT_VERSION));

    QJsonObject result;
    result.insert(QStringLiteral("protocolVersion"), protocolVersion);
    result.insert(QStringLiteral("capabilities"), capabilities);
    result.insert(QStringLiteral("serverInfo"), serverInfo);
    result.insert(QStringLiteral("instructions"),
                   QStringLiteral("Read-only access to saved Bugshot sessions. Tools never capture, "
                                  "modify, delete, or export data."));
    return result;
}

QJsonObject stringProperty(const QString &description)
{
    QJsonObject property;
    property.insert(QStringLiteral("type"), QStringLiteral("string"));
    property.insert(QStringLiteral("description"), description);
    return property;
}

QJsonArray toolDefinitions()
{
    QJsonObject idProperty = stringProperty(
        QStringLiteral("Session directory name returned by list_sessions."));

    QJsonObject idSchemaProperties;
    idSchemaProperties.insert(QStringLiteral("id"), idProperty);
    QJsonArray idRequired{QStringLiteral("id")};
    QJsonObject idSchema;
    idSchema.insert(QStringLiteral("type"), QStringLiteral("object"));
    idSchema.insert(QStringLiteral("properties"), idSchemaProperties);
    idSchema.insert(QStringLiteral("required"), idRequired);
    idSchema.insert(QStringLiteral("additionalProperties"), false);

    QJsonObject emptySchema;
    emptySchema.insert(QStringLiteral("type"), QStringLiteral("object"));
    emptySchema.insert(QStringLiteral("properties"), QJsonObject{});
    emptySchema.insert(QStringLiteral("additionalProperties"), false);

    QJsonObject list;
    list.insert(QStringLiteral("name"), QStringLiteral("list_sessions"));
    list.insert(QStringLiteral("description"),
                QStringLiteral("List saved Bugshot sessions with metadata. Does not read image pixels."));
    list.insert(QStringLiteral("inputSchema"), emptySchema);

    QJsonObject read;
    read.insert(QStringLiteral("name"), QStringLiteral("read_session"));
    read.insert(QStringLiteral("description"),
                QStringLiteral("Read one saved session manifest and verify its image path, byte "
                               "size, file hash, and decoded pixel hash. Does not return image bytes."));
    read.insert(QStringLiteral("inputSchema"), idSchema);

    QJsonObject annotations;
    annotations.insert(QStringLiteral("name"), QStringLiteral("read_annotations"));
    annotations.insert(QStringLiteral("description"),
                       QStringLiteral("Read annotations from one saved session."));
    annotations.insert(QStringLiteral("inputSchema"), idSchema);

    return QJsonArray{list, read, annotations};
}

QJsonObject toolCallResult(const QJsonObject &structured)
{
    QJsonObject textContent;
    textContent.insert(QStringLiteral("type"), QStringLiteral("text"));
    textContent.insert(
        QStringLiteral("text"),
        QString::fromUtf8(QJsonDocument(structured).toJson(QJsonDocument::Compact)));

    QJsonObject result;
    result.insert(QStringLiteral("content"), QJsonArray{textContent});
    result.insert(QStringLiteral("structuredContent"), structured);
    result.insert(QStringLiteral("isError"), false);
    return result;
}

} // namespace

McpServer::McpServer(QString sessionsRoot)
    : sessionsRoot_(std::move(sessionsRoot))
{
}

QByteArray McpServer::makeErrorResponse(const QJsonValue &id, int code, const QString &message)
{
    QJsonObject error;
    error.insert(QStringLiteral("code"), code);
    error.insert(QStringLiteral("message"), message);

    QJsonObject root;
    root.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    root.insert(QStringLiteral("id"), id);
    root.insert(QStringLiteral("error"), error);
    return encodeObject(root);
}

QByteArray McpServer::makeOversizeResponse()
{
    return makeErrorResponse(QJsonValue(), -32600,
                             QStringLiteral("Message exceeds 1048576 bytes."));
}

QByteArray McpServer::handleMessage(const QByteArray &message) const
{
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(message, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return makeErrorResponse(QJsonValue(), -32700, QStringLiteral("Parse error."));
    }

    const QJsonObject request = document.object();
    const bool hasId = request.contains(QStringLiteral("id"));
    const QJsonValue id = request.value(QStringLiteral("id"));
    if (hasId && !(id.isString() || id.isDouble() || id.isNull())) {
        return makeErrorResponse(QJsonValue(), -32600, QStringLiteral("Invalid request id."));
    }
    const auto fail = [&](int code, const QString &error) -> QByteArray {
        return hasId ? makeErrorResponse(id, code, error) : QByteArray();
    };

    if (request.value(QStringLiteral("jsonrpc")).toString() != QStringLiteral("2.0"))
        return fail(-32600, QStringLiteral("Invalid JSON-RPC version."));
    if (!request.value(QStringLiteral("method")).isString())
        return fail(-32600, QStringLiteral("Method must be a string."));
    if (request.contains(QStringLiteral("params"))
        && !request.value(QStringLiteral("params")).isObject()) {
        return fail(-32602, QStringLiteral("Params must be an object."));
    }

    const QString method = request.value(QStringLiteral("method")).toString();
    const QJsonObject params = request.value(QStringLiteral("params")).toObject();

    if (method == QStringLiteral("initialize")) {
        if (!hasId)
            return {};
        return makeResult(id, initializeResult(params));
    }
    if (method == QStringLiteral("notifications/initialized"))
        return {};
    if (method == QStringLiteral("notifications/cancelled"))
        return {};
    if (method == QStringLiteral("ping")) {
        if (!hasId)
            return {};
        return makeResult(id, QJsonObject{});
    }
    if (method == QStringLiteral("tools/list")) {
        if (!hasId)
            return {};
        QJsonObject result;
        result.insert(QStringLiteral("tools"), toolDefinitions());
        return makeResult(id, result);
    }
    if (method != QStringLiteral("tools/call"))
        return fail(-32601, QStringLiteral("Method not found."));

    if (!hasId)
        return {};
    if (!params.value(QStringLiteral("name")).isString())
        return makeErrorResponse(id, -32602, QStringLiteral("tools/call requires a tool name."));
    if (params.contains(QStringLiteral("arguments"))
        && !params.value(QStringLiteral("arguments")).isObject()) {
        return makeErrorResponse(id, -32602,
                                 QStringLiteral("tools/call arguments must be an object."));
    }

    const QString tool = params.value(QStringLiteral("name")).toString();
    const QJsonObject arguments = params.value(QStringLiteral("arguments")).toObject();
    QJsonObject structured;
    QString readerError;

    if (tool == QStringLiteral("list_sessions")) {
        if (!arguments.isEmpty()) {
            return makeErrorResponse(id, -32602,
                                     QStringLiteral("list_sessions takes no arguments."));
        }
        if (!listSessions(sessionsRoot_, &structured, &readerError))
            return makeErrorResponse(id, -32000, readerError);
    } else if (tool == QStringLiteral("read_session")
               || tool == QStringLiteral("read_annotations")) {
        if (arguments.size() != 1 || !arguments.value(QStringLiteral("id")).isString()
            || arguments.value(QStringLiteral("id")).toString().isEmpty()) {
            return makeErrorResponse(id, -32602,
                                     QStringLiteral("The tool requires a string id."));
        }
        const QString sessionId = arguments.value(QStringLiteral("id")).toString();
        const bool ok = tool == QStringLiteral("read_session")
                            ? readSession(sessionsRoot_, sessionId, &structured, &readerError)
                            : readAnnotations(sessionsRoot_, sessionId, &structured, &readerError);
        if (!ok)
            return makeErrorResponse(id, -32000, readerError);
    } else {
        return makeErrorResponse(id, -32602,
                                 QStringLiteral("Unknown tool: %1").arg(tool));
    }

    return makeResult(id, toolCallResult(structured));
}

} // namespace bugshot::mcp
