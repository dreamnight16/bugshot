#include "infra/session_store.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QProcess>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

constexpr int kTimeoutMs = 5000;

QString mcpExecutable()
{
    QString name = QStringLiteral("bugshot_mcp");
#ifdef Q_OS_WIN
    name += QStringLiteral(".exe");
#endif
    return QCoreApplication::applicationDirPath() + QLatin1Char('/') + name;
}

class McpProcess {
public:
    ~McpProcess() { stop(); }

    bool start(const QString &program, const QStringList &arguments)
    {
        process_.setProgram(program);
        process_.setArguments(arguments);
        process_.setProcessChannelMode(QProcess::SeparateChannels);
        process_.start();
        if (!process_.waitForStarted(kTimeoutMs)) {
            error_ = QStringLiteral("Could not start bugshot_mcp: %1").arg(process_.errorString());
            return false;
        }
        return true;
    }

    bool send(const QJsonObject &message)
    {
        return sendRaw(QJsonDocument(message).toJson(QJsonDocument::Compact));
    }

    bool sendRaw(const QByteArray &line)
    {
        if (process_.write(line + '\n') != line.size() + 1
            || !process_.waitForBytesWritten(kTimeoutMs)) {
            error_ = QStringLiteral("Could not write to bugshot_mcp.");
            return false;
        }
        return true;
    }

    bool read(QJsonObject *response)
    {
        for (;;) {
            const int newline = buffer_.indexOf('\n');
            if (newline >= 0) {
                const QByteArray line = buffer_.left(newline);
                buffer_.remove(0, newline + 1);
                QJsonParseError parseError{};
                const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);
                if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                    error_ = QStringLiteral("bugshot_mcp wrote a non-JSON response.");
                    return false;
                }
                *response = document.object();
                return true;
            }
            if (!process_.waitForReadyRead(kTimeoutMs)) {
                error_ = QStringLiteral("Timed out waiting for bugshot_mcp. %1")
                             .arg(QString::fromUtf8(process_.readAllStandardError()));
                return false;
            }
            buffer_.append(process_.readAllStandardOutput());
        }
    }

    QJsonObject request(const QString &method, const QJsonValue &id,
                        const QJsonObject &params, bool *ok)
    {
        QJsonObject message;
        message.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
        message.insert(QStringLiteral("id"), id);
        message.insert(QStringLiteral("method"), method);
        if (!params.isEmpty())
            message.insert(QStringLiteral("params"), params);
        if (!send(message)) {
            *ok = false;
            return {};
        }
        QJsonObject response;
        if (!read(&response)) {
            *ok = false;
            return {};
        }
        *ok = true;
        return response;
    }

    void stop()
    {
        if (process_.state() == QProcess::NotRunning)
            return;
        process_.closeWriteChannel();
        if (!process_.waitForFinished(2000)) {
            process_.kill();
            process_.waitForFinished(2000);
        }
    }

    int exitCode() const { return process_.exitCode(); }
    QString error() const { return error_; }

private:
    QProcess process_;
    QByteArray buffer_;
    QString error_;
};

QJsonObject makeManifest(const QImage &image, const QString &imageFile, const QString &source)
{
    QJsonObject manifest;
    manifest.insert(QStringLiteral("schemaVersion"), 1);
    manifest.insert(QStringLiteral("app"), QStringLiteral("bugshot-qt"));
    manifest.insert(QStringLiteral("appVersion"), QStringLiteral("0.1.0"));
    manifest.insert(QStringLiteral("createdAt"),
                    QStringLiteral("2026-12-07T10:00:00.000+08:00"));
    manifest.insert(QStringLiteral("source"), source);

    QJsonObject imageInfo;
    imageInfo.insert(QStringLiteral("width"), image.width());
    imageInfo.insert(QStringLiteral("height"), image.height());
    imageInfo.insert(QStringLiteral("sha256"), bugshot::infra::imageSha256(image));
    manifest.insert(QStringLiteral("image"), imageInfo);

    QJsonObject pin;
    pin.insert(QStringLiteral("id"), QStringLiteral("00000000-0000-0000-0000-000000000001"));
    pin.insert(QStringLiteral("type"), QStringLiteral("Pin"));
    pin.insert(QStringLiteral("color"), QStringLiteral("#e85d3a"));
    pin.insert(QStringLiteral("width"), 3.0);
    pin.insert(QStringLiteral("comment"), QStringLiteral("check the button"));
    pin.insert(QStringLiteral("number"), 1);
    pin.insert(QStringLiteral("points"), QJsonArray{QJsonArray{1, 2}});

    QJsonArray annotations;
    annotations.append(pin);
    manifest.insert(QStringLiteral("annotations"), annotations);
    manifest.insert(QStringLiteral("imageFile"), imageFile);
    return manifest;
}

bool writeManifest(const QString &directory, const QJsonObject &manifest)
{
    QFile file(QDir(directory).filePath(QStringLiteral("session.json")));
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(QJsonDocument(manifest).toJson(QJsonDocument::Indented))
           == file.size();
}

bool writeSession(const QString &directory, const QImage &image, const QString &imageFile,
                  const QString &source = QStringLiteral("Test window"))
{
    if (!QDir().mkpath(directory))
        return false;
    if (imageFile == QStringLiteral("capture.png")
        && !image.save(QDir(directory).filePath(imageFile), "PNG")) {
        return false;
    }
    return writeManifest(directory, makeManifest(image, imageFile, source));
}

bool startClient(McpProcess *client, const QString &root)
{
    return client->start(mcpExecutable(),
                         QStringList{QStringLiteral("--sessions-dir"),
                                     QDir::toNativeSeparators(root)});
}

QJsonObject resultObject(const QJsonObject &response)
{
    return response.value(QStringLiteral("result")).toObject();
}

int errorCode(const QJsonObject &response)
{
    return response.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toInt();
}

} // namespace

class McpStdioTests : public QObject {
    Q_OBJECT

private slots:
    void initializeAndListTools();
    void versionUsesGuiApplicationName();
    void listsAndReadsSavedSession();
    void rejectsUnknownToolAndCorruptSession();
    void rejectsEscapingImagePath();
    void rejectsSymlinkedSession();
};

void McpStdioTests::initializeAndListTools()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/sessions");
    QVERIFY(QDir().mkpath(root));

    McpProcess client;
    QVERIFY2(startClient(&client, root), qPrintable(client.error()));

    bool ok = false;
    QJsonObject initParams;
    initParams.insert(QStringLiteral("protocolVersion"), QStringLiteral("2025-06-18"));
    initParams.insert(QStringLiteral("capabilities"), QJsonObject{});
    QJsonObject clientInfo;
    clientInfo.insert(QStringLiteral("name"), QStringLiteral("bugshot-test"));
    clientInfo.insert(QStringLiteral("version"), QStringLiteral("1"));
    initParams.insert(QStringLiteral("clientInfo"), clientInfo);
    const QJsonObject initialize =
        client.request(QStringLiteral("initialize"), 1, initParams, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QVERIFY(!initialize.contains(QStringLiteral("error")));
    const QJsonObject initResult = resultObject(initialize);
    QCOMPARE(initResult.value(QStringLiteral("protocolVersion")).toString(),
             QStringLiteral("2025-06-18"));
    QCOMPARE(initResult.value(QStringLiteral("serverInfo"))
                 .toObject()
                 .value(QStringLiteral("name"))
                 .toString(),
             QStringLiteral("bugshot_mcp"));

    QJsonObject initialized;
    initialized.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    initialized.insert(QStringLiteral("method"), QStringLiteral("notifications/initialized"));
    QVERIFY2(client.send(initialized), qPrintable(client.error()));

    const QJsonObject list = client.request(QStringLiteral("tools/list"), 2, QJsonObject{}, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QVERIFY(!list.contains(QStringLiteral("error")));
    const QJsonArray tools = resultObject(list).value(QStringLiteral("tools")).toArray();
    QCOMPARE(tools.size(), 3);
    QStringList names;
    for (const QJsonValue &value : tools)
        names.append(value.toObject().value(QStringLiteral("name")).toString());
    QVERIFY(names.contains(QStringLiteral("list_sessions")));
    QVERIFY(names.contains(QStringLiteral("read_session")));
    QVERIFY(names.contains(QStringLiteral("read_annotations")));

    const QJsonObject ping = client.request(QStringLiteral("ping"), 3, QJsonObject{}, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QVERIFY(!ping.contains(QStringLiteral("error")));
    QVERIFY(resultObject(ping).isEmpty());

    client.stop();
    QCOMPARE(client.exitCode(), 0);
}

void McpStdioTests::versionUsesGuiApplicationName()
{
    // QStandardPaths::AppDataLocation is derived from the application name.
    // --version exposes that name, so this catches a drift that would make the
    // server read a different sessions directory than the GUI.
    QProcess process;
    process.setProgram(mcpExecutable());
    process.setArguments({QStringLiteral("--version")});
    process.start();
    QVERIFY(process.waitForStarted(kTimeoutMs));
    QVERIFY(process.waitForFinished(kTimeoutMs));
    QCOMPARE(process.exitStatus(), QProcess::NormalExit);
    QCOMPARE(process.exitCode(), 0);
    const QString output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    QVERIFY2(output.startsWith(QStringLiteral("Bugshot ")), qPrintable(output));
}

void McpStdioTests::listsAndReadsSavedSession()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/sessions");
    QVERIFY(QDir().mkpath(root));

    QImage image(8, 6, QImage::Format_RGB32);
    image.fill(QColor(12, 34, 56));
    QVERIFY(writeSession(root + QStringLiteral("/valid"), image, QStringLiteral("capture.png"),
                         QStringLiteral("Save dialog")));

    McpProcess client;
    QVERIFY2(startClient(&client, root), qPrintable(client.error()));

    bool ok = false;
    QJsonObject arguments;
    QJsonObject call;
    call.insert(QStringLiteral("name"), QStringLiteral("list_sessions"));
    call.insert(QStringLiteral("arguments"), arguments);
    const QJsonObject list =
        client.request(QStringLiteral("tools/call"), 2, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QVERIFY(!list.contains(QStringLiteral("error")));
    const QJsonObject listData =
        resultObject(list).value(QStringLiteral("structuredContent")).toObject();
    QCOMPARE(listData.value(QStringLiteral("total")).toInt(), 1);
    const QJsonArray sessions = listData.value(QStringLiteral("sessions")).toArray();
    QCOMPARE(sessions.size(), 1);
    const QJsonObject summary = sessions.at(0).toObject();
    QCOMPARE(summary.value(QStringLiteral("id")).toString(), QStringLiteral("valid"));
    QVERIFY(summary.value(QStringLiteral("readable")).toBool());
    QCOMPARE(summary.value(QStringLiteral("annotationCount")).toInt(), 1);

    arguments.insert(QStringLiteral("id"), QStringLiteral("valid"));
    call.insert(QStringLiteral("name"), QStringLiteral("read_session"));
    call.insert(QStringLiteral("arguments"), arguments);
    const QJsonObject read = client.request(QStringLiteral("tools/call"), 3, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QVERIFY(!read.contains(QStringLiteral("error")));
    const QJsonObject readData =
        resultObject(read).value(QStringLiteral("structuredContent")).toObject();
    QCOMPARE(readData.value(QStringLiteral("manifest"))
                 .toObject()
                 .value(QStringLiteral("source"))
                 .toString(),
             QStringLiteral("Save dialog"));
    const QJsonObject imageData = readData.value(QStringLiteral("image")).toObject();
    QVERIFY(imageData.value(QStringLiteral("hashMatches")).toBool());
    QVERIFY(imageData.value(QStringLiteral("sizeBytes")).toDouble() > 0);
    QCOMPARE(imageData.value(QStringLiteral("fileSha256")).toString().size(), 64);
    QCOMPARE(imageData.value(QStringLiteral("computedSha256")).toString().size(), 64);

    call.insert(QStringLiteral("name"), QStringLiteral("read_annotations"));
    const QJsonObject annotations =
        client.request(QStringLiteral("tools/call"), 4, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QVERIFY(!annotations.contains(QStringLiteral("error")));
    const QJsonObject annotationData =
        resultObject(annotations).value(QStringLiteral("structuredContent")).toObject();
    QCOMPARE(annotationData.value(QStringLiteral("count")).toInt(), 1);
    QCOMPARE(annotationData.value(QStringLiteral("annotations"))
                 .toArray()
                 .at(0)
                 .toObject()
                 .value(QStringLiteral("comment"))
                 .toString(),
             QStringLiteral("check the button"));

    const QString responseText =
        QString::fromUtf8(QJsonDocument(read).toJson(QJsonDocument::Compact));
    QVERIFY(!responseText.contains(temp.path()));

    client.stop();
    QCOMPARE(client.exitCode(), 0);
}

void McpStdioTests::rejectsUnknownToolAndCorruptSession()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/sessions");
    QVERIFY(QDir().mkpath(root));

    QImage image(8, 6, QImage::Format_RGB32);
    image.fill(QColor(12, 34, 56));
    QVERIFY(writeSession(root + QStringLiteral("/valid"), image, QStringLiteral("capture.png")));

    QDir().mkpath(root + QStringLiteral("/corrupt"));
    QFile corrupt(root + QStringLiteral("/corrupt/session.json"));
    QVERIFY(corrupt.open(QIODevice::WriteOnly));
    corrupt.write("{ schemaVersion: 1,");
    corrupt.close();

    QVERIFY(writeSession(root + QStringLiteral("/tampered"), image, QStringLiteral("capture.png")));
    QImage tamperedImage(8, 6, QImage::Format_RGB32);
    tamperedImage.fill(QColor(200, 100, 50));
    QVERIFY(tamperedImage.save(root + QStringLiteral("/tampered/capture.png"), "PNG"));

    McpProcess client;
    QVERIFY2(startClient(&client, root), qPrintable(client.error()));

    bool ok = false;
    QJsonObject call;
    call.insert(QStringLiteral("name"), QStringLiteral("unknown_tool"));
    call.insert(QStringLiteral("arguments"), QJsonObject{});
    const QJsonObject unknown =
        client.request(QStringLiteral("tools/call"), 2, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QCOMPARE(errorCode(unknown), -32602);

    QJsonObject arguments;
    arguments.insert(QStringLiteral("id"), QStringLiteral("corrupt"));
    call.insert(QStringLiteral("name"), QStringLiteral("read_session"));
    call.insert(QStringLiteral("arguments"), arguments);
    const QJsonObject corruptRead =
        client.request(QStringLiteral("tools/call"), 3, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QCOMPARE(errorCode(corruptRead), -32000);

    arguments.insert(QStringLiteral("id"), QStringLiteral("tampered"));
    call.insert(QStringLiteral("arguments"), arguments);
    const QJsonObject tamperedRead =
        client.request(QStringLiteral("tools/call"), 4, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QCOMPARE(errorCode(tamperedRead), -32000);

    QJsonObject missingId;
    call.insert(QStringLiteral("arguments"), missingId);
    const QJsonObject missing =
        client.request(QStringLiteral("tools/call"), 5, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QCOMPARE(errorCode(missing), -32602);

    QVERIFY2(client.sendRaw("{"), qPrintable(client.error()));
    QJsonObject parseFailure;
    QVERIFY2(client.read(&parseFailure), qPrintable(client.error()));
    QCOMPARE(errorCode(parseFailure), -32700);

    const QJsonObject list =
        client.request(QStringLiteral("tools/call"), 6,
                       QJsonObject{{QStringLiteral("name"), QStringLiteral("list_sessions")}},
                       &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QVERIFY(!list.contains(QStringLiteral("error")));
    const QJsonArray sessions =
        resultObject(list).value(QStringLiteral("structuredContent")).toObject()
            .value(QStringLiteral("sessions")).toArray();
    bool sawCorrupt = false;
    for (const QJsonValue &value : sessions) {
        const QJsonObject item = value.toObject();
        if (item.value(QStringLiteral("id")).toString() == QStringLiteral("corrupt")) {
            sawCorrupt = true;
            QVERIFY(!item.value(QStringLiteral("readable")).toBool());
            QVERIFY(!item.value(QStringLiteral("error")).toString().isEmpty());
        }
    }
    QVERIFY(sawCorrupt);

    client.stop();
    QCOMPARE(client.exitCode(), 0);
}

void McpStdioTests::rejectsEscapingImagePath()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/sessions");
    QVERIFY(QDir().mkpath(root));

    QImage image(8, 6, QImage::Format_RGB32);
    image.fill(QColor(12, 34, 56));
    QVERIFY(image.save(temp.path() + QStringLiteral("/outside.png"), "PNG"));

    QVERIFY(writeSession(root + QStringLiteral("/escape-relative"), image,
                         QStringLiteral("../outside.png")));
    QVERIFY(writeSession(root + QStringLiteral("/escape-absolute"), image,
                         temp.path() + QStringLiteral("/outside.png")));
    QVERIFY(writeSession(root + QStringLiteral("/escape-nested"), image,
                         QStringLiteral("sub/capture.png")));

    McpProcess client;
    QVERIFY2(startClient(&client, root), qPrintable(client.error()));

    bool ok = false;
    const QStringList ids{
        QStringLiteral("escape-relative"),
        QStringLiteral("escape-absolute"),
        QStringLiteral("escape-nested"),
    };
    for (int i = 0; i < ids.size(); ++i) {
        QJsonObject call;
        call.insert(QStringLiteral("name"), QStringLiteral("read_session"));
        QJsonObject arguments;
        arguments.insert(QStringLiteral("id"), ids.at(i));
        call.insert(QStringLiteral("arguments"), arguments);
        const QJsonObject response =
            client.request(QStringLiteral("tools/call"), i + 2, call, &ok);
        QVERIFY2(ok, qPrintable(client.error()));
        QCOMPARE(errorCode(response), -32000);
        QVERIFY(!QString::fromUtf8(QJsonDocument(response).toJson(QJsonDocument::Compact))
                     .contains(temp.path()));
    }

    QJsonObject call;
    call.insert(QStringLiteral("name"), QStringLiteral("read_annotations"));
    QJsonObject arguments;
    arguments.insert(QStringLiteral("id"), QStringLiteral("escape-relative"));
    call.insert(QStringLiteral("arguments"), arguments);
    const QJsonObject annotations =
        client.request(QStringLiteral("tools/call"), 5, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QCOMPARE(errorCode(annotations), -32000);

    client.stop();
    QCOMPARE(client.exitCode(), 0);
}

void McpStdioTests::rejectsSymlinkedSession()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/sessions");
    QVERIFY(QDir().mkpath(root));
    const QString outside = temp.path() + QStringLiteral("/outside");
    QImage image(8, 6, QImage::Format_RGB32);
    image.fill(QColor(12, 34, 56));
    QVERIFY(writeSession(outside, image, QStringLiteral("capture.png")));

    const QString link = root + QStringLiteral("/link");
    bool linked = false;
#ifdef Q_OS_WIN
    const std::wstring linkPath = QDir::toNativeSeparators(link).toStdWString();
    const std::wstring targetPath = QDir::toNativeSeparators(outside).toStdWString();
    linked = CreateSymbolicLinkW(linkPath.c_str(), targetPath.c_str(),
                                 SYMBOLIC_LINK_FLAG_DIRECTORY | 0x2)
             != 0;
    if (!linked) {
        // Junction creation does not need Developer Mode. The reader treats a
        // junction as another reparse point and must not follow it outside.
        linked = QProcess::execute(
                     QStringLiteral("cmd.exe"),
                     QStringList{QStringLiteral("/c"), QStringLiteral("mklink"),
                                 QStringLiteral("/J"), QDir::toNativeSeparators(link),
                                 QDir::toNativeSeparators(outside)})
                 == 0;
    }
#else
    linked = QFile::link(outside, link);
#endif
    if (!linked)
        QSKIP("Creating a symlink or junction is not permitted here.");
    QVERIFY(QFileInfo(link).isSymLink() || QFileInfo(link).isJunction());

    McpProcess client;
    QVERIFY2(startClient(&client, root), qPrintable(client.error()));

    bool ok = false;
    QJsonObject call;
    call.insert(QStringLiteral("name"), QStringLiteral("list_sessions"));
    call.insert(QStringLiteral("arguments"), QJsonObject{});
    const QJsonObject list = client.request(QStringLiteral("tools/call"), 2, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    const QJsonArray sessions =
        resultObject(list).value(QStringLiteral("structuredContent")).toObject()
            .value(QStringLiteral("sessions")).toArray();
    for (const QJsonValue &value : sessions)
        QVERIFY(value.toObject().value(QStringLiteral("id")).toString() != QStringLiteral("link"));

    call.insert(QStringLiteral("name"), QStringLiteral("read_session"));
    QJsonObject arguments;
    arguments.insert(QStringLiteral("id"), QStringLiteral("link"));
    call.insert(QStringLiteral("arguments"), arguments);
    const QJsonObject read = client.request(QStringLiteral("tools/call"), 3, call, &ok);
    QVERIFY2(ok, qPrintable(client.error()));
    QCOMPARE(errorCode(read), -32000);

    client.stop();
    QCOMPARE(client.exitCode(), 0);
}

int runMcpStdioTests(int argc, char **argv)
{
    McpStdioTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "test_mcp_stdio.moc"
