#include "core/xray_adapter.h"
#include "core/xray_config_builder.h"
#include "core/chain_server_resolver.h"
#include "runtime/core_process_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

using namespace coredeck;

class Socks5Relay final : public QObject {
    struct Session {
        QTcpSocket* client{nullptr};
        QTcpSocket* upstream{nullptr};
        QByteArray buffered;
        int state{0}; // 0 = greeting, 1 = request, 2 = relay
    };

public:
    explicit Socks5Relay(QObject* parent = nullptr) : QObject(parent) {
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            while (server_.hasPendingConnections()) {
                auto* client = server_.nextPendingConnection();
                auto* session = new Session;
                session->client = client;
                sessions_.insert(client, session);
                connect(client, &QTcpSocket::readyRead, this, [this, client] { readClient(client); });
                connect(client, &QTcpSocket::disconnected, this, [this, client] { removeSession(client); });
            }
        });
    }

    bool listen() { return server_.listen(QHostAddress::LocalHost, 0); }
    quint16 port() const { return server_.serverPort(); }
    QStringList destinations() const { return destinations_; }

private:
    void removeSession(QTcpSocket* client) {
        Session* session = sessions_.take(client);
        if (!session) return;
        if (session->upstream) {
            session->upstream->disconnect(this);
            session->upstream->abort();
            session->upstream->deleteLater();
        }
        session->client->deleteLater();
        delete session;
    }

    void readClient(QTcpSocket* client) {
        Session* session = sessions_.value(client, nullptr);
        if (!session) return;
        if (session->state == 2) {
            if (session->upstream) session->upstream->write(client->readAll());
            return;
        }
        session->buffered += client->readAll();
        if (session->state == 0) {
            if (session->buffered.size() < 2) return;
            const int methodCount = static_cast<unsigned char>(session->buffered.at(1));
            if (session->buffered.size() < 2 + methodCount) return;
            session->buffered.remove(0, 2 + methodCount);
            client->write(QByteArray::fromHex("0500"));
            session->state = 1;
        }
        if (session->state == 1) connectRequestedTarget(session);
    }

    void connectRequestedTarget(Session* session) {
        const QByteArray& data = session->buffered;
        if (data.size() < 4) return;
        if (static_cast<unsigned char>(data.at(0)) != 5 ||
            static_cast<unsigned char>(data.at(1)) != 1) {
            session->client->write(QByteArray::fromHex("05070001000000000000"));
            session->client->disconnectFromHost();
            return;
        }
        const int addressType = static_cast<unsigned char>(data.at(3));
        int offset = 4;
        QString host;
        if (addressType == 1) {
            if (data.size() < offset + 4 + 2) return;
            host = QStringLiteral("%1.%2.%3.%4")
                .arg(static_cast<unsigned char>(data.at(offset)))
                .arg(static_cast<unsigned char>(data.at(offset + 1)))
                .arg(static_cast<unsigned char>(data.at(offset + 2)))
                .arg(static_cast<unsigned char>(data.at(offset + 3)));
            offset += 4;
        } else if (addressType == 3) {
            if (data.size() < offset + 1) return;
            const int length = static_cast<unsigned char>(data.at(offset++));
            if (data.size() < offset + length + 2) return;
            host = QString::fromUtf8(data.mid(offset, length));
            offset += length;
        } else {
            session->client->write(QByteArray::fromHex("05080001000000000000"));
            session->client->disconnectFromHost();
            return;
        }
        if (data.size() < offset + 2) return;
        const quint16 port = static_cast<quint16>(
            (static_cast<unsigned char>(data.at(offset)) << 8) |
             static_cast<unsigned char>(data.at(offset + 1)));
        session->buffered.remove(0, offset + 2);
        destinations_.append(host + QLatin1Char(':') + QString::number(port));

        session->upstream = new QTcpSocket(this);
        QTcpSocket* upstream = session->upstream;
        QTcpSocket* client = session->client;
        connect(upstream, &QTcpSocket::connected, this, [session, upstream, client] {
            client->write(QByteArray::fromHex("05000001000000000000"));
            session->state = 2;
            if (!session->buffered.isEmpty()) {
                upstream->write(session->buffered);
                session->buffered.clear();
            }
        });
        connect(upstream, &QTcpSocket::readyRead, this, [upstream, client] {
            client->write(upstream->readAll());
        });
        connect(upstream, &QTcpSocket::disconnected, this, [client] {
            client->disconnectFromHost();
        });
        connect(upstream, &QTcpSocket::errorOccurred, this, [client, upstream](QAbstractSocket::SocketError) {
            if (upstream->state() != QAbstractSocket::ConnectedState) {
                client->write(QByteArray::fromHex("05050001000000000000"));
                client->disconnectFromHost();
            }
        });
        upstream->connectToHost(host, port);
    }

    QTcpServer server_;
    QHash<QTcpSocket*, Session*> sessions_;
    QStringList destinations_;
};

class XrayMultiInstanceSmokeTests final : public QObject {
    Q_OBJECT
private:
    static bool waitForListener(quint16 port) {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < 7000) {
            QTcpSocket socket;
            socket.connectToHost(QStringLiteral("127.0.0.1"), port);
            if (socket.waitForConnected(150)) {
                socket.disconnectFromHost();
                return true;
            }
            QCoreApplication::processEvents();
            QTest::qWait(50);
        }
        return false;
    }

private slots:
    void forwardsRealTrafficThroughTwoXrayProxyHops() {
        const QString executable = qEnvironmentVariable("COREDECK_XRAY_EXECUTABLE");
        if (executable.isEmpty())
            QSKIP("Set COREDECK_XRAY_EXECUTABLE to run the real two-hop Xray traffic test.");

        Socks5Relay entryProxy;
        Socks5Relay exitProxy;
        QVERIFY(entryProxy.listen());
        QVERIFY(exitProxy.listen());
        qInfo() << "CHAIN-TEST: mock SOCKS proxies listening";

        QTcpServer targetServer;
        QVERIFY(targetServer.listen(QHostAddress::LocalHost, 0));
        qInfo() << "CHAIN-TEST: HTTP target listening";
        connect(&targetServer, &QTcpServer::newConnection, &targetServer, [&targetServer] {
            while (targetServer.hasPendingConnections()) {
                QTcpSocket* socket = targetServer.nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, socket, [socket] {
                    QByteArray request = socket->property("requestBuffer").toByteArray();
                    request += socket->readAll();
                    socket->setProperty("requestBuffer", request);
                    if (!request.contains("\r\n\r\n") || socket->property("answered").toBool())
                        return;
                    socket->setProperty("answered", true);
                    const QByteArray body("COREDECK_CHAIN_OK");
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: "
                        + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    socket->disconnectFromHost();
                });
            }
        });

        quint16 socksPort = 0;
        for (quint16 candidate = 24000; candidate < 30000; candidate = static_cast<quint16>(candidate + 7)) {
            QTcpServer socksProbe, httpProbe, metricsProbe;
            if (socksProbe.listen(QHostAddress::LocalHost, candidate) &&
                httpProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(candidate + 1)) &&
                metricsProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(candidate + 20000))) {
                socksPort = candidate;
                break;
            }
        }
        QVERIFY(socksPort != 0);
        qInfo() << "CHAIN-TEST: selected local ports" << socksPort;

        Instance instance;
        instance.id = QUuid::createUuid();
        instance.name = QStringLiteral("Two-hop traffic test");
        instance.socksPort = socksPort;
        instance.httpPort = static_cast<quint16>(socksPort + 1);
        instance.profileId = QUuid::createUuid();
        instance.serverId = QUuid::createUuid();

        Server entry;
        entry.id = QUuid::createUuid();
        entry.profileId = instance.profileId;
        entry.name = QStringLiteral("Entry SOCKS");
        entry.protocol = QStringLiteral("socks");
        entry.address = QStringLiteral("127.0.0.1");
        entry.port = entryProxy.port();
        entry.settingsJson = QStringLiteral("{}");

        Server exit;
        exit.id = QUuid::createUuid();
        exit.profileId = instance.profileId;
        exit.name = QStringLiteral("Exit SOCKS");
        exit.protocol = QStringLiteral("socks");
        exit.address = QStringLiteral("127.0.0.1");
        exit.port = exitProxy.port();
        exit.settingsJson = QStringLiteral("{}");

        Server selectedChain;
        selectedChain.id = QUuid::createUuid();
        selectedChain.profileId = instance.profileId;
        selectedChain.name = QStringLiteral("Entry -> Exit");
        selectedChain.protocol = QStringLiteral("chain");
        selectedChain.address = QStringLiteral("chain");
        selectedChain.port = 1;
        selectedChain.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("serverIds"), QJsonArray{
                entry.id.toString(QUuid::WithoutBraces),
                exit.id.toString(QUuid::WithoutBraces)
            }}
        }).toJson(QJsonDocument::Compact));
        const auto resolvedChain = resolveChainServers({entry, exit}, selectedChain);
        QVERIFY2(resolvedChain.ok(), qPrintable(resolvedChain.error));
        QCOMPARE(resolvedChain.servers.size(), 2);
        const auto built = XrayConfigBuilder().build(instance, resolvedChain.servers);
        QVERIFY2(built.ok, qPrintable(built.error));
        qInfo() << "CHAIN-TEST: generated config";

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString configPath = directory.filePath(QStringLiteral("chain.json"));
        QFile config(configPath);
        QVERIFY(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray configBytes = built.document.toJson(QJsonDocument::Indented);
        QCOMPARE(config.write(configBytes), static_cast<qint64>(configBytes.size()));
        config.close();

        QProcess xray;
        xray.setProcessChannelMode(QProcess::MergedChannels);
        xray.start(executable, {QStringLiteral("run"), QStringLiteral("-c"), configPath});
        QVERIFY2(xray.waitForStarted(5000), qPrintable(xray.errorString()));
        qInfo() << "CHAIN-TEST: Xray process started";
        const bool listening = waitForListener(instance.socksPort);
        if (!listening) {
            const QString output = QString::fromUtf8(xray.readAll());
            xray.kill();
            xray.waitForFinished(3000);
            QFAIL(qPrintable(QStringLiteral("Xray did not open its SOCKS inbound: %1").arg(output)));
        }

        qInfo() << "CHAIN-TEST: Xray inbound listening";
        QNetworkAccessManager manager;
        QNetworkProxy localProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), instance.socksPort);
        localProxy.setCapabilities(QNetworkProxy::TunnelingCapability | QNetworkProxy::HostNameLookupCapability);
        manager.setProxy(localProxy);
        QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/chain-check").arg(targetServer.serverPort())));
        request.setTransferTimeout(10000);
        qInfo() << "CHAIN-TEST: sending HTTP request through SOCKS inbound";
        QNetworkReply* reply = manager.get(request);
        QTRY_VERIFY_WITH_TIMEOUT(reply->isFinished(), 12000);
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QString networkError = reply->errorString();
        qInfo() << "CHAIN-TEST: HTTP request finished" << status << networkError;
        reply->deleteLater();

        xray.terminate();
        if (!xray.waitForFinished(3000)) {
            xray.kill();
            xray.waitForFinished(3000);
        }

        qInfo() << "CHAIN-TEST: checking hop destinations" << entryProxy.destinations() << exitProxy.destinations();
        QVERIFY2(status == 200, qPrintable(QStringLiteral("HTTP through Xray chain failed (%1): %2")
            .arg(status).arg(networkError)));
        QCOMPARE(body, QByteArray("COREDECK_CHAIN_OK"));
        QVERIFY2(entryProxy.destinations().contains(
            QStringLiteral("127.0.0.1:%1").arg(exitProxy.port())),
            "Entry hop did not carry the connection to the exit SOCKS server.");
        QVERIFY2(exitProxy.destinations().contains(
            QStringLiteral("127.0.0.1:%1").arg(targetServer.serverPort())),
            "Exit hop did not carry the request to the final HTTP destination.");
    }

    void startsFourIndependentXrayInstances() {
        const QString executable = qEnvironmentVariable("COREDECK_XRAY_EXECUTABLE");
        if (executable.isEmpty())
            QSKIP("Set COREDECK_XRAY_EXECUTABLE to run the real-core integration smoke test.");

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        CoreProcessManager manager;
        QList<QUuid> instanceIds;
        QList<quint16> socksPorts;

        for (int index = 0; index < 4; ++index) {
            Instance instance;
            instance.name = QStringLiteral("Xray smoke %1").arg(index + 1);
            instance.socksPort = static_cast<quint16>(19080 + index * 2);
            instance.httpPort = static_cast<quint16>(instance.socksPort + 1);
            instance.profileId = QUuid::createUuid();
            instance.serverId = QUuid::createUuid();

            Server server;
            server.id = instance.serverId;
            server.profileId = instance.profileId;
            server.name = QStringLiteral("Local smoke endpoint");
            server.protocol = QStringLiteral("vless");
            server.address = QStringLiteral("127.0.0.1");
            server.port = 443;
            server.settingsJson = QStringLiteral(R"({"user":"11111111-1111-4111-8111-111111111111","security":"tls","sni":"localhost"})");

            const auto built = XrayConfigBuilder().build(instance, server);
            QVERIFY2(built.ok, qPrintable(built.error));
            const QString configPath = directory.filePath(QStringLiteral("xray-%1.json").arg(index + 1));
            QFile config(configPath);
            QVERIFY(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QCOMPARE(config.write(built.document.toJson(QJsonDocument::Indented)),
                     static_cast<qint64>(built.document.toJson(QJsonDocument::Indented).size()));
            config.close();

            const QString dataDirectory = directory.filePath(QStringLiteral("instance-%1").arg(index + 1));
            QVERIFY(QDir().mkpath(dataDirectory));
            CoreProcess* process = manager.start(instance.id, executable,
                XrayAdapter().argumentsForConfig(configPath), dataDirectory);
            QVERIFY2(process, "CoreProcessManager rejected an independent Xray process.");
            instanceIds.append(instance.id);
            socksPorts.append(instance.socksPort);
        }

        QCOMPARE(manager.count(), 4);
        for (const auto& id : instanceIds) {
            CoreProcess* process = manager.find(id);
            QVERIFY(process);
            QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Running, 10000);
        }
        for (const auto port : socksPorts)
            QVERIFY2(waitForListener(port), qPrintable(QStringLiteral("Xray SOCKS inbound did not listen on %1").arg(port)));

        manager.stopAll();
        for (const auto& id : instanceIds) {
            CoreProcess* process = manager.find(id);
            QVERIFY(process);
            QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Stopped, 7000);
            QVERIFY(manager.remove(id));
        }
        QCOMPARE(manager.count(), 0);
    }
};

QTEST_GUILESS_MAIN(XrayMultiInstanceSmokeTests)
#include "test_xray_multi_instance_smoke.moc"
