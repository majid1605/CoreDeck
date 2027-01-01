#include "runtime/warp_manager.h"
#include "core/singbox_config_builder.h"
#include "domain/instance.h"
#include "domain/profile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QSet>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace coredeck;

namespace {

class FakeCloudflareApi final : public QObject {
public:
    explicit FakeCloudflareApi(QObject* parent = nullptr) : QObject(parent)
    {
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            while (server_.hasPendingConnections()) {
                QTcpSocket* socket = server_.nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                    if (responded_.contains(socket)) return;
                    buffers_[socket] += socket->readAll();
                    const qsizetype headerEnd = buffers_[socket].indexOf("\r\n\r\n");
                    if (headerEnd < 0) return;
                    const QByteArray header = buffers_[socket].left(headerEnd);
                    const QRegularExpression lengthPattern(QStringLiteral("(?im)^Content-Length:\\s*(\\d+)"));
                    const auto match = lengthPattern.match(QString::fromLatin1(header));
                    const qsizetype bodyLength = match.hasMatch() ? match.captured(1).toLongLong() : 0;
                    if (buffers_[socket].size() < headerEnd + 4 + bodyLength) return;
                    const QByteArray requestBody = buffers_[socket].mid(headerEnd + 4, bodyLength);
                    responded_.insert(socket);
                    const QList<QByteArray> firstLine = header.split('\n').value(0).trimmed().split(' ');
                    const QByteArray method = firstLine.value(0);
                    const QByteArray path = firstLine.value(1);
                    requests_.append({method, path, requestBody, header});
                    respond(socket, method, path);
                });
                connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
                    buffers_.remove(socket);
                    responded_.remove(socket);
                    socket->deleteLater();
                });
            }
        });
    }

    bool start()
    {
        return server_.listen(QHostAddress::LocalHost, 0);
    }
    quint16 port() const { return server_.serverPort(); }
    int requestCount() const { return requests_.size(); }
    QByteArray requestBody(int index) const { return requests_.at(index).body; }
    QByteArray requestHeader(int index) const { return requests_.at(index).header; }
    QByteArray requestMethod(int index) const { return requests_.at(index).method; }
    QByteArray requestPath(int index) const { return requests_.at(index).path; }
    void setPeerPublicKey(const QByteArray& value) { peerPublicKey_ = value; }

private:
    struct Request { QByteArray method; QByteArray path; QByteArray body; QByteArray header; };

    void respond(QTcpSocket* socket, const QByteArray& method, const QByteArray& path)
    {
        int status = 200;
        QByteArray body;
        if (method == "POST" && path.endsWith("/reg")) {
            body = R"({"id":"device-1","token":"token-1"})";
        } else if (method == "PATCH" && path.endsWith("/reg/device-1")) {
            const QJsonObject peer{
                {QStringLiteral("public_key"), QString::fromLatin1(peerPublicKey_)},
                {QStringLiteral("endpoint"), QJsonObject{
                    {QStringLiteral("v4"), QStringLiteral("162.159.198.2:443")},
                    {QStringLiteral("v6"), QStringLiteral("[2606:4700:103::2]:443")}
                }}
            };
            const QJsonObject response{
                {QStringLiteral("id"), QStringLiteral("device-1")},
                {QStringLiteral("config"), QJsonObject{
                    {QStringLiteral("peers"), QJsonArray{peer}},
                    {QStringLiteral("interface"), QJsonObject{
                        {QStringLiteral("addresses"), QJsonObject{
                            {QStringLiteral("v4"), QStringLiteral("172.16.0.2/32")},
                            {QStringLiteral("v6"), QStringLiteral("2606:4700:110::2/128")}
                        }}
                    }}
                }},
                {QStringLiteral("account"), QJsonObject{
                    {QStringLiteral("id"), QStringLiteral("account-1")},
                    {QStringLiteral("account_type"), QStringLiteral("free")},
                    {QStringLiteral("license"), QString()},
                    {QStringLiteral("premium_data"), 0}
                }}
            };
            body = QJsonDocument(response).toJson(QJsonDocument::Compact);
        } else if (method == "GET" && path.endsWith("/reg/device-1/account")) {
            body = R"({"id":"account-1","account_type":"unlimited","license":"AAAA-BBBB-CCCC","premium_data":987654})";
        } else if (method == "PUT" && path.endsWith("/reg/device-1/account")) {
            body = R"({"success":true})";
        } else if (method == "DELETE" && path.endsWith("/reg/device-1")) {
            status = 204;
        } else {
            status = 404;
            body = R"({"errors":[{"message":"unknown test endpoint"}]})";
        }
        const QByteArray reason = status == 204 ? "No Content" : (status == 200 ? "OK" : "Not Found");
        QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + " " + reason + "\r\n";
        response += "Content-Type: application/json\r\n";
        response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
        response += "Connection: close\r\n\r\n";
        response += body;
        socket->write(response);
        socket->flush();
        socket->disconnectFromHost();
    }

    QTcpServer server_;
    QHash<QTcpSocket*, QByteArray> buffers_;
    QSet<QTcpSocket*> responded_;
    QList<Request> requests_;
    QByteArray peerPublicKey_ = QByteArrayLiteral("-----BEGIN PUBLIC KEY-----\nMFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEaxfR8uEsQkf4vOblY6RA8ncDfYEt6zOg9KE5RdiYwpZP40Li/hp/m47n60p8D54WK84zV2sxXs7LtkBoN79R9Q==\n-----END PUBLIC KEY-----");
};

class ScopedSecretTool final {
public:
    explicit ScopedSecretTool(const QString& directory, bool failStore = false)
        : hadTool_(qEnvironmentVariableIsSet("COREDECK_SECRET_TOOL_PATH")),
          previousTool_(qgetenv("COREDECK_SECRET_TOOL_PATH")),
          hadSecretPath_(qEnvironmentVariableIsSet("COREDECK_TEST_SECRET_PATH")),
          previousSecretPath_(qgetenv("COREDECK_TEST_SECRET_PATH"))
    {
#ifdef Q_OS_WIN
        Q_UNUSED(failStore)
        secretPath_ = QDir(directory).filePath(QStringLiteral("secrets/warp-account.key.dpapi"));
        valid_ = !failStore;
        return;
#elif defined(Q_OS_MACOS)
        Q_UNUSED(directory)
        // The integration tests use a unique temporary keyring identifier, so
        // the real macOS Keychain entry is isolated from normal CoreDeck data.
        // Failure injection is not possible without replacing the OS Keychain.
        valid_ = !failStore;
        return;
#elif !defined(Q_OS_LINUX)
        Q_UNUSED(directory)
        Q_UNUSED(failStore)
        valid_ = false;
        return;
#endif
        scriptPath_ = QDir(directory).filePath(QStringLiteral("secret-tool-mock.sh"));
        secretPath_ = QDir(directory).filePath(QStringLiteral("mock-system-keyring-item"));
        QFile script(scriptPath_);
        if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
        const QByteArray storeCommand = failStore
            ? QByteArrayLiteral("  store) exit 3 ;;\n")
            : QByteArrayLiteral("  store) cat > \"$COREDECK_TEST_SECRET_PATH\" ;;\n");
        const QByteArray contents =
            QByteArrayLiteral("#!/bin/sh\ncase \"$1\" in\n") + storeCommand +
            "  lookup) [ -f \"$COREDECK_TEST_SECRET_PATH\" ] || exit 1; cat \"$COREDECK_TEST_SECRET_PATH\"; printf '\\n' ;;\n"
            "  clear) rm -f \"$COREDECK_TEST_SECRET_PATH\" ;;\n"
            "  *) exit 2 ;;\nesac\n";
        if (script.write(contents) != contents.size()) return;
        script.close();
        if (!QFile::setPermissions(scriptPath_, QFile::permissions(scriptPath_) |
                QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther))
            return;
        qputenv("COREDECK_SECRET_TOOL_PATH", scriptPath_.toUtf8());
        qputenv("COREDECK_TEST_SECRET_PATH", secretPath_.toUtf8());
        valid_ = true;
    }

    ~ScopedSecretTool()
    {
        if (hadTool_) qputenv("COREDECK_SECRET_TOOL_PATH", previousTool_);
        else qunsetenv("COREDECK_SECRET_TOOL_PATH");
        if (hadSecretPath_) qputenv("COREDECK_TEST_SECRET_PATH", previousSecretPath_);
        else qunsetenv("COREDECK_TEST_SECRET_PATH");
    }

    bool isValid() const { return valid_; }
    QString keyPath() const { return secretPath_; }
    QString platformKeyFileName() const
    {
#ifdef Q_OS_WIN
        return QStringLiteral("warp-account.key.dpapi");
#else
        return QStringLiteral("warp-keyring-id");
#endif
    }

private:
    bool hadTool_{false};
    QByteArray previousTool_;
    bool hadSecretPath_{false};
    QByteArray previousSecretPath_;
    QString scriptPath_;
    QString secretPath_;
    bool valid_{false};
};

} // namespace

class WarpManagerTests final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY2(settingsDirectory_.isValid(), "Unable to create isolated settings directory.");
        QCoreApplication::setOrganizationName(QStringLiteral("CoreDeckTests"));
        QCoreApplication::setApplicationName(QStringLiteral("WarpManagerTests"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory_.path());
    }

    void refusesCleartextRemoteApiEndpoint()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QUrl insecureUrl(QStringLiteral("http://warp-api.example.test/v0a4471"));
        WarpManager manager(directory.path(), insecureUrl);
        QSignalSpy finished(&manager, &WarpManager::operationFinished);

        manager.registerDevice(true);

        QCOMPARE(finished.count(), 1);
        const auto result = finished.takeFirst();
        QVERIFY(!result.at(0).toBool());
        QVERIFY(manager.lastError().contains(QStringLiteral("require HTTPS")));
        QVERIFY(!manager.isRegistered());
    }

    void registrationRequiresExplicitTermsAcceptance()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        FakeCloudflareApi api;
        QVERIFY(api.start());
        const QUrl baseUrl(QStringLiteral("http://127.0.0.1:%1/v0a4471").arg(api.port()));
        WarpManager manager(directory.path(), baseUrl);
        QSignalSpy finished(&manager, &WarpManager::operationFinished);
        manager.registerDevice(false);
        QCOMPARE(finished.count(), 1);
        QVERIFY(!finished.takeFirst().at(0).toBool());
        QCOMPARE(api.requestCount(), 0);
        QVERIFY(!manager.isRegistered());
    }

    void registrationRejectsP256PublicPointOutsideCurve()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ScopedSecretTool secretTool(directory.path());
        if (!secretTool.isValid()) QSKIP("Secure WARP key storage is not implemented on this platform.");

        // SubjectPublicKeyInfo for id-ecPublicKey / prime256v1 with an
        // uncompressed all-zero point. The DER is structurally valid, but the
        // point is not on P-256 and must not be accepted.
        const QByteArray algorithm = QByteArray::fromHex(
            "301306072a8648ce3d020106082a8648ce3d030107");
        QByteArray point(65, char(0));
        point[0] = char(0x04);
        QByteArray bitString;
        bitString.append(char(0x03));
        bitString.append(char(66));
        bitString.append(char(0x00));
        bitString.append(point);
        const QByteArray content = algorithm + bitString;
        QByteArray invalidPointDer;
        invalidPointDer.append(char(0x30));
        invalidPointDer.append(char(content.size()));
        invalidPointDer.append(content);

        FakeCloudflareApi api;
        QVERIFY(api.start());
        api.setPeerPublicKey(invalidPointDer.toBase64());
        const QUrl baseUrl(QStringLiteral("http://127.0.0.1:%1/v0a4471").arg(api.port()));
        WarpManager manager(directory.path(), baseUrl);
        QSignalSpy finished(&manager, &WarpManager::operationFinished);

        manager.registerDevice(true);
        QTRY_COMPARE(finished.count(), 1);
        const auto result = finished.takeFirst();
        QVERIFY(!result.at(0).toBool());
        QVERIFY(manager.lastError().contains(QStringLiteral("invalid P-256")));
        QVERIFY(!manager.isRegistered());
        // The manager must revoke the just-created device after rejecting
        // Cloudflare's invalid MASQUE public key, rather than leave an orphan.
        QCOMPARE(api.requestCount(), 3);
        QCOMPARE(api.requestMethod(2), QByteArrayLiteral("DELETE"));
    }

    void registrationEnrollsP256AndPersistsOnlyEncryptedSecrets()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ScopedSecretTool secretTool(directory.path());
        if (!secretTool.isValid()) QSKIP("Secure WARP key storage is not implemented on this platform.");
        FakeCloudflareApi api;
        QVERIFY(api.start());
        const QUrl baseUrl(QStringLiteral("http://127.0.0.1:%1/v0a4471").arg(api.port()));
        WarpManager manager(directory.path(), baseUrl);
        QSignalSpy finished(&manager, &WarpManager::operationFinished);

        manager.registerDevice(true);
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY2(finished.takeFirst().at(0).toBool(), qPrintable(manager.lastError()));
        QVERIFY(manager.isRegistered());
        const QVariantMap status = manager.status();
        QCOMPARE(status.value(QStringLiteral("deviceId")).toString(), QStringLiteral("device-1"));
        QCOMPARE(status.value(QStringLiteral("endpointV4")).toString(), QStringLiteral("162.159.198.2"));
        QCOMPARE(status.value(QStringLiteral("endpointV6")).toString(), QStringLiteral("2606:4700:103::2"));
        QCOMPARE(status.value(QStringLiteral("addressV4")).toString(), QStringLiteral("172.16.0.2/32"));
        QCOMPARE(status.value(QStringLiteral("addressV6")).toString(), QStringLiteral("2606:4700:110::2/128"));
        QVERIFY(!manager.accountSettings().value(QStringLiteral("privateKey")).toString().isEmpty());
        QVERIFY(!manager.accountSettings().value(QStringLiteral("publicKey")).toString().isEmpty());
        QCOMPARE(manager.accountSettings().value(QStringLiteral("sni")).toString(), QStringLiteral("www.cloudflare.com"));

        QCOMPARE(api.requestCount(), 2);
        QCOMPARE(api.requestMethod(0), QByteArrayLiteral("POST"));
        QCOMPARE(api.requestMethod(1), QByteArrayLiteral("PATCH"));
        QVERIFY2(api.requestHeader(0).toLower().contains("user-agent: warp for android"),
                 api.requestHeader(0).constData());
        QVERIFY2(api.requestHeader(0).toLower().contains("cf-client-version: a-6.35-4471"),
                 api.requestHeader(0).constData());
        const QJsonObject enroll = QJsonDocument::fromJson(api.requestBody(1)).object();
        QCOMPARE(enroll.value(QStringLiteral("key_type")).toString(), QStringLiteral("secp256r1"));
        QCOMPARE(enroll.value(QStringLiteral("tunnel_type")).toString(), QStringLiteral("masque"));

        const QString secrets = QDir(directory.path()).filePath(QStringLiteral("secrets"));
        const QString encryptedPath = QDir(secrets).filePath(QStringLiteral("warp-account.enc"));
        QVERIFY(QFileInfo::exists(encryptedPath));
        if (!secretTool.keyPath().isEmpty()) QVERIFY(QFileInfo::exists(secretTool.keyPath()));
        QVERIFY(!QFileInfo::exists(QDir(secrets).filePath(QStringLiteral("warp-account.key"))));
        QFile encrypted(encryptedPath);
        QVERIFY(encrypted.open(QIODevice::ReadOnly));
        const QByteArray ciphertext = encrypted.readAll();
        QVERIFY(ciphertext.startsWith("CDW1"));
        QVERIFY(!ciphertext.contains("token-1"));
        QVERIFY(!ciphertext.contains("privateKey"));
        QVERIFY(!ciphertext.contains("device-1"));
#ifndef Q_OS_WIN
        const auto permissions = QFile::permissions(encryptedPath);
        QVERIFY(!(permissions & QFileDevice::ReadGroup));
        QVERIFY(!(permissions & QFileDevice::ReadOther));
        const auto directoryPermissions = QFile::permissions(secrets);
        QVERIFY(!(directoryPermissions & QFileDevice::ExeOther));
#endif

        // Windows does not allow deleting a file while this test's QFile handle remains open.
        encrypted.close();

        WarpManager reloaded(directory.path(), baseUrl);
        QVERIFY(reloaded.isRegistered());
        QCOMPARE(reloaded.status().value(QStringLiteral("deviceId")).toString(), QStringLiteral("device-1"));
        QCOMPARE(reloaded.accountSettings().value(QStringLiteral("ip")).toString(), QStringLiteral("172.16.0.2/32"));
        QSignalSpy removed(&reloaded, &WarpManager::operationFinished);
        reloaded.removeDevice();
        QTRY_COMPARE(removed.count(), 1);
        const QList<QVariant> removeResult = removed.takeFirst();
        QVERIFY2(removeResult.at(0).toBool(), qPrintable(removeResult.at(1).toString()));
        QVERIFY(!QFileInfo::exists(encryptedPath));
        QVERIFY(!QFileInfo::exists(secretTool.keyPath()));
    }

    void encryptedIdentitySurvivesMovingPortableDataDirectoryOnSameUser()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ScopedSecretTool secretTool(directory.path());
        if (!secretTool.isValid()) QSKIP("Secure WARP key storage is not implemented on this platform.");
        FakeCloudflareApi api;
        QVERIFY(api.start());
        const QUrl baseUrl(QStringLiteral("http://127.0.0.1:%1/v0a4471").arg(api.port()));
        const QString originalData = QDir(directory.path()).filePath(QStringLiteral("portable-a"));
        const QString movedData = QDir(directory.path()).filePath(QStringLiteral("portable-b"));
        QVERIFY(QDir().mkpath(originalData));
        WarpManager original(originalData, baseUrl);
        QSignalSpy finished(&original, &WarpManager::operationFinished);
        original.registerDevice(true);
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY2(finished.takeFirst().at(0).toBool(), qPrintable(original.lastError()));

        const QString sourceSecrets = QDir(originalData).filePath(QStringLiteral("secrets"));
        const QString targetSecrets = QDir(movedData).filePath(QStringLiteral("secrets"));
        QVERIFY(QDir().mkpath(targetSecrets));
        for (const QString& name : {QStringLiteral("warp-account.enc"), secretTool.platformKeyFileName()})
            QVERIFY(QFile::copy(QDir(sourceSecrets).filePath(name), QDir(targetSecrets).filePath(name)));

        WarpManager moved(movedData, baseUrl);
        QVERIFY2(moved.isRegistered(), qPrintable(moved.lastError()));
        QCOMPARE(moved.status().value(QStringLiteral("deviceId")).toString(), QStringLiteral("device-1"));
        QSignalSpy removed(&moved, &WarpManager::operationFinished);
        moved.removeDevice();
        QTRY_COMPARE(removed.count(), 1);
        QVERIFY(removed.takeFirst().at(0).toBool());
    }

    void registrationFailsClosedWhenOperatingSystemSecretStoreIsUnavailable()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ScopedSecretTool secretTool(directory.path(), true);
        if (!secretTool.isValid()) QSKIP("Secure WARP key storage is not implemented on this platform.");
        FakeCloudflareApi api;
        QVERIFY(api.start());
        const QUrl baseUrl(QStringLiteral("http://127.0.0.1:%1/v0a4471").arg(api.port()));
        WarpManager manager(directory.path(), baseUrl);
        QSignalSpy finished(&manager, &WarpManager::operationFinished);

        manager.registerDevice(true);
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(!finished.takeFirst().at(0).toBool());
        QVERIFY(!manager.isRegistered());
        QVERIFY(!QFileInfo::exists(QDir(directory.path()).filePath(QStringLiteral("secrets/warp-account.enc"))));
        if (!secretTool.keyPath().isEmpty()) QVERIFY(!QFileInfo::exists(secretTool.keyPath()));
        QCOMPARE(api.requestCount(), 3);
        QCOMPARE(api.requestMethod(2), QByteArrayLiteral("DELETE"));
    }

    void managedWARPProfileServerInjectsSecretsOnlyAtBuildTime()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ScopedSecretTool secretTool(directory.path());
        if (!secretTool.isValid()) QSKIP("Secure WARP key storage is not implemented on this platform.");
        FakeCloudflareApi api;
        QVERIFY(api.start());
        const QUrl baseUrl(QStringLiteral("http://127.0.0.1:%1/v0a4471").arg(api.port()));
        WarpManager manager(directory.path(), baseUrl);
        QSignalSpy finished(&manager, &WarpManager::operationFinished);
        manager.registerDevice(true);
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(finished.takeFirst().at(0).toBool());

        qputenv("COREDECK_PORTABLE_DATA_DIR", directory.path().toUtf8());
        QSettings settings;
        const QString key = QStringLiteral("cores/useSingBoxLx");
        const bool hadPrevious = settings.contains(key);
        const QVariant previous = settings.value(key);
        const QString endpointModeKey = QStringLiteral("warp/endpointMode");
        const QString autoEndpointKey = QStringLiteral("warp/autoEndpoint");
        const QString autoEndpointPortKey = QStringLiteral("warp/autoEndpointPort");
        const QString autoEndpointsKey = QStringLiteral("warp/autoEndpoints");
        const QString vhttpKey = QStringLiteral("warp/vhttp");
        const bool hadVhttp = settings.contains(vhttpKey);
        const QVariant previousVhttp = settings.value(vhttpKey);
        const bool hadEndpointMode = settings.contains(endpointModeKey);
        const bool hadAutoEndpoint = settings.contains(autoEndpointKey);
        const bool hadAutoEndpointPort = settings.contains(autoEndpointPortKey);
        const bool hadAutoEndpoints = settings.contains(autoEndpointsKey);
        const QVariant previousEndpointMode = settings.value(endpointModeKey);
        const QVariant previousAutoEndpoint = settings.value(autoEndpointKey);
        const QVariant previousAutoEndpointPort = settings.value(autoEndpointPortKey);
        const QVariant previousAutoEndpoints = settings.value(autoEndpointsKey);
        settings.setValue(key, true);
        settings.setValue(endpointModeKey, QStringLiteral("auto"));
        settings.setValue(autoEndpointKey, QStringLiteral("162.159.198.55"));
        settings.setValue(autoEndpointPortKey, 8443);
        const QString validAutoEndpoints = QStringLiteral(R"([{"host":"162.159.198.55","port":8443,"latencyMs":12},{"host":"162.159.198.56","port":443,"latencyMs":19}])");
        settings.setValue(autoEndpointsKey, validAutoEndpoints);
        settings.sync();

        Instance instance;
        instance.name = QStringLiteral("WARP test");
        instance.socksPort = 18080;
        instance.httpPort = 18081;
        Server server;
        server.name = QStringLiteral("Managed WARP");
        server.protocol = QStringLiteral("masque");
        server.address = QStringLiteral("managed-warp");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"warpManaged":true})");

        const auto result = SingBoxConfigBuilder([] {
            SingBoxRuntimeInfo runtime;
            runtime.valid = true;
            runtime.singBoxLx = true;
            runtime.version = QStringLiteral("1.14.9-lx.56");
            return runtime;
        }).build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const QJsonArray outbounds = result.document.object().value(QStringLiteral("outbounds")).toArray();
        QJsonObject masque;
        QJsonObject failover;
        QJsonArray masqueCandidates;
        for (const QJsonValue& value : outbounds) {
            const QJsonObject item = value.toObject();
            if (item.value(QStringLiteral("type")).toString() == QStringLiteral("masque")) {
                masqueCandidates.append(item);
                if (masque.isEmpty()) masque = item;
            }
            if (item.value(QStringLiteral("type")).toString() == QStringLiteral("urltest")
                && item.value(QStringLiteral("tag")).toString() == QStringLiteral("proxy"))
                failover = item;
        }
        QCOMPARE(masqueCandidates.size(), 2);
        QVERIFY(!masque.isEmpty());
        QCOMPARE(masque.value(QStringLiteral("server")).toString(), QStringLiteral("162.159.198.55"));
        QCOMPARE(masque.value(QStringLiteral("server_port")).toInt(), 8443);
        QCOMPARE(masqueCandidates.at(1).toObject().value(QStringLiteral("server")).toString(), QStringLiteral("162.159.198.56"));
        QCOMPARE(masqueCandidates.at(1).toObject().value(QStringLiteral("server_port")).toInt(), 443);
        QCOMPARE(masqueCandidates.at(0).toObject().value(QStringLiteral("tag")).toString(), QStringLiteral("proxy-candidate-0"));
        QCOMPARE(masqueCandidates.at(1).toObject().value(QStringLiteral("tag")).toString(), QStringLiteral("proxy-candidate-1"));
        const QJsonArray failoverMembers = failover.value(QStringLiteral("outbounds")).toArray();
        QCOMPARE(failoverMembers.size(), 2);
        QCOMPARE(failoverMembers.at(0).toString(), QStringLiteral("proxy-candidate-0"));
        QCOMPARE(failoverMembers.at(1).toString(), QStringLiteral("proxy-candidate-1"));
        QCOMPARE(failover.value(QStringLiteral("interval")).toString(), QStringLiteral("30s"));
        QVERIFY(failover.value(QStringLiteral("interrupt_exist_connections")).toBool());
        settings.setValue(autoEndpointsKey,
            QStringLiteral(R"([{"host":"127.0.0.1","port":443,"latencyMs":1},{"host":"162.159.198.56","port":443,"latencyMs":19}])"));
        settings.sync();
        const auto rejectedEndpointPool = SingBoxConfigBuilder([] {
            SingBoxRuntimeInfo runtime;
            runtime.valid = true;
            runtime.singBoxLx = true;
            runtime.version = QStringLiteral("1.14.9-lx.56");
            return runtime;
        }).build(instance, server);
        QVERIFY(!rejectedEndpointPool.ok);
        QVERIFY(rejectedEndpointPool.error.contains(QStringLiteral("valid unicast IP")));
        settings.setValue(autoEndpointsKey, validAutoEndpoints);

        // Both MASQUE carriers must remain selectable. In automatic endpoint
        // failover mode every candidate must preserve the selected carrier.
        for (const QString& carrier : {QStringLiteral("h2"), QStringLiteral("h3")}) {
            settings.setValue(vhttpKey, carrier);
            settings.sync();
            const auto carrierResult = SingBoxConfigBuilder([] {
                SingBoxRuntimeInfo runtime;
                runtime.valid = true;
                runtime.singBoxLx = true;
                runtime.version = QStringLiteral("1.14.9-lx.56");
                return runtime;
            }).build(instance, server);
            QVERIFY2(carrierResult.ok, qPrintable(carrierResult.error));
            int carrierCount = 0;
            for (const QJsonValue& value : carrierResult.document.object()
                     .value(QStringLiteral("outbounds")).toArray()) {
                const QJsonObject outbound = value.toObject();
                if (outbound.value(QStringLiteral("type")).toString() != QStringLiteral("masque"))
                    continue;
                ++carrierCount;
                QCOMPARE(outbound.value(QStringLiteral("vhttp")).toString(), carrier);
            }
            QCOMPARE(carrierCount, 2);
        }
        settings.setValue(vhttpKey, QStringLiteral("auto"));
        settings.sync();

        QCOMPARE(masque.value(QStringLiteral("ip")).toString(), QStringLiteral("172.16.0.2/32"));
        QCOMPARE(masque.value(QStringLiteral("ipv6")).toString(), QStringLiteral("2606:4700:110::2/128"));
        QVERIFY(!masque.value(QStringLiteral("private_key")).toString().isEmpty());
        QVERIFY(!masque.value(QStringLiteral("public_key")).toString().isEmpty());
        QCOMPARE(masque.value(QStringLiteral("tls")).toObject().value(QStringLiteral("server_name")).toString(),
                 QStringLiteral("www.cloudflare.com"));
        QCOMPARE(server.settingsJson, QStringLiteral(R"({"warpManaged":true})"));

        if (hadPrevious) settings.setValue(key, previous); else settings.remove(key);
        if (hadEndpointMode) settings.setValue(endpointModeKey, previousEndpointMode); else settings.remove(endpointModeKey);
        if (hadAutoEndpoint) settings.setValue(autoEndpointKey, previousAutoEndpoint); else settings.remove(autoEndpointKey);
        if (hadAutoEndpointPort) settings.setValue(autoEndpointPortKey, previousAutoEndpointPort); else settings.remove(autoEndpointPortKey);
        if (hadAutoEndpoints) settings.setValue(autoEndpointsKey, previousAutoEndpoints); else settings.remove(autoEndpointsKey);
        if (hadVhttp) settings.setValue(vhttpKey, previousVhttp); else settings.remove(vhttpKey);
        settings.sync();
        qunsetenv("COREDECK_PORTABLE_DATA_DIR");
        QSignalSpy removed(&manager, &WarpManager::operationFinished);
        manager.removeDevice();
        QTRY_COMPARE(removed.count(), 1);
        QVERIFY(removed.takeFirst().at(0).toBool());
    }

    void refreshesLicenseAndRemovesDevice()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ScopedSecretTool secretTool(directory.path());
        if (!secretTool.isValid()) QSKIP("Secure WARP key storage is not implemented on this platform.");
        FakeCloudflareApi api;
        QVERIFY(api.start());
        const QUrl baseUrl(QStringLiteral("http://127.0.0.1:%1/v0a4471").arg(api.port()));
        WarpManager manager(directory.path(), baseUrl);
        QSignalSpy finished(&manager, &WarpManager::operationFinished);

        manager.registerDevice(true);
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(finished.takeFirst().at(0).toBool());

        manager.setLicense(QStringLiteral("AAAA-BBBB-CCCC"));
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY2(finished.takeFirst().at(0).toBool(), qPrintable(manager.lastError()));
        QCOMPARE(manager.status().value(QStringLiteral("accountType")).toString(), QStringLiteral("unlimited"));
        QCOMPARE(manager.status().value(QStringLiteral("premiumData")).toLongLong(), qint64(987654));
        QCOMPARE(api.requestMethod(2), QByteArrayLiteral("PUT"));
        const QJsonObject licenseBody = QJsonDocument::fromJson(api.requestBody(2)).object();
        QCOMPARE(licenseBody.value(QStringLiteral("license")).toString(), QStringLiteral("AAAA-BBBB-CCCC"));
        QCOMPARE(api.requestMethod(3), QByteArrayLiteral("GET"));

        manager.removeDevice();
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(finished.takeFirst().at(0).toBool());
        QVERIFY(!manager.isRegistered());
        QVERIFY(!QFileInfo::exists(QDir(directory.path()).filePath(QStringLiteral("secrets/warp-account.enc"))));
        if (!secretTool.keyPath().isEmpty()) QVERIFY(!QFileInfo::exists(secretTool.keyPath()));
        QVERIFY(!QFileInfo::exists(QDir(directory.path()).filePath(QStringLiteral("secrets/warp-account.key"))));
        QCOMPARE(api.requestMethod(4), QByteArrayLiteral("DELETE"));
    }
private:
    QTemporaryDir settingsDirectory_;
};

QTEST_GUILESS_MAIN(WarpManagerTests)
#include "test_warp_manager.moc"
