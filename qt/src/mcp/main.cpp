#include "mcp/mcp_server.h"

#include "infra/session_store.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFileInfo>

#include <iostream>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

void setBinaryStandardStreams()
{
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
}

// MCP stdio messages are newline-delimited JSON. Keep the line bounded while
// draining an oversized line so the next request starts at a message boundary.
bool readLine(QByteArray *line, bool *tooLarge)
{
    line->clear();
    *tooLarge = false;
    bool any = false;
    int character = 0;
    while ((character = std::cin.get()) != EOF) {
        any = true;
        if (character == '\n')
            return true;
        if (character == '\r')
            continue;
        if (line->size() < bugshot::mcp::McpServer::kMaxMessageBytes)
            line->append(static_cast<char>(character));
        else
            *tooLarge = true;
    }
    return any;
}

bool writeResponse(const QByteArray &response)
{
    std::cout.write(response.constData(), response.size());
    std::cout.put('\n');
    std::cout.flush();
    return static_cast<bool>(std::cout);
}

} // namespace

int main(int argc, char *argv[])
{
    setBinaryStandardStreams();

    QCoreApplication application(argc, argv);
    // Must match the GUI: QStandardPaths::AppDataLocation includes the
    // application name, and sessionsRootPath() reads it.
    QCoreApplication::setApplicationName(QString::fromLatin1(bugshot::infra::kApplicationName));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(BUGSHOT_VERSION));
    QCoreApplication::setOrganizationName(QStringLiteral("DreamNight"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Read-only Bugshot session server over MCP stdio."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption sessionsOption(
        QStringLiteral("sessions-dir"),
        QStringLiteral("Read sessions from this directory instead of the application data directory."),
        QStringLiteral("path"));
    parser.addOption(sessionsOption);
    parser.process(application);

    const QString sessionsRoot =
        parser.isSet(sessionsOption)
            ? QFileInfo(parser.value(sessionsOption)).absoluteFilePath()
            : bugshot::infra::sessionsRootPath();

    std::cerr << "bugshot_mcp: read-only MCP server on stdio" << std::endl;
    bugshot::mcp::McpServer server(sessionsRoot);

    QByteArray line;
    bool tooLarge = false;
    while (readLine(&line, &tooLarge)) {
        if (tooLarge) {
            if (!writeResponse(bugshot::mcp::McpServer::makeOversizeResponse()))
                return 1;
            continue;
        }
        line = line.trimmed();
        if (line.isEmpty())
            continue;
        const QByteArray response = server.handleMessage(line);
        if (!response.isEmpty() && !writeResponse(response))
            return 1;
    }
    return 0;
}
