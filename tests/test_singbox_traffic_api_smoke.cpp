#include "core/singbox_adapter.h"
#include "core/singbox_config_builder.h"
#include "core/singbox_traffic_parser.h"
#include "runtime/core_process_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QTest>

using namespace coredeck;

class SingBoxTrafficApiSmokeTests final : public QObject {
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
    void streamsAuthenticatedTrafficAndCountsRealProxiedBytes() {
        const QString executable = qEnvironmentVariable("COREDECK_SINGBOX_EXECUTABLE");
        if (executable.isEmpty())
            QSKIP("Set COREDECK_SINGBOX_EXECUTABLE to run the live sing-box traffic API smoke test.");

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        CoreProcessManager processManager;

        Instance instance;
        instance.name = QStringLiteral("sing-box traffic smoke");
        instance.socksPort = 21080;
        instance.httpPort = 21081;
        instance.profileId = QUuid::createUuid();
        instance.serverId = QUuid::createUuid();

        Server server;
        server.id = instance.serverId;
        server.profileId = instance.profileId;
        server.name = QStringLiteral("Local Hysteria2 smoke endpoint");
        server.protocol = QStringLiteral("hysteria2");
        server.address = QStringLiteral("127.0.0.1");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"password":"smoke-password","sni":"traffic.example.org"})");

        const QString secret = QUuid::createUuid().toString(QUuid::WithoutBraces)
            + QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto built = SingBoxConfigBuilder().build(instance, server, secret);
        QVERIFY2(built.ok, qPrintable(built.error));

        // Keep the builder's real inbounds and Clash API, but route test traffic
        // through a local direct outbound so the test needs no public proxy server.
        QJsonObject runtimeConfig = built.document.object();
        runtimeConfig.insert(QStringLiteral("outbounds"), QJsonArray{
            QJsonObject{{QStringLiteral("type"), QStringLiteral("direct")},
                        {QStringLiteral("tag"), QStringLiteral("proxy")}}
        });
        const QJsonDocument runtimeDocument(runtimeConfig);
        const QString configPath = directory.filePath(QStringLiteral("sing-box.json"));
        QFile config(configPath);
        QVERIFY(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray configBytes = runtimeDocument.toJson(QJsonDocument::Indented);
        QCOMPARE(config.write(configBytes), static_cast<qint64>(configBytes.size()));
        config.close();

        const QString dataDirectory = directory.filePath(QStringLiteral("instance"));
        QVERIFY(QDir().mkpath(dataDirectory));
        CoreProcess* process = processManager.start(instance.id, executable,
            SingBoxAdapter().argumentsForConfig(configPath), dataDirectory);
        QVERIFY2(process, "CoreProcessManager rejected the sing-box process.");
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Running, 10000);

        const quint16 controllerPort = static_cast<quint16>(instance.socksPort + 20000);
        QVERIFY2(waitForListener(controllerPort),
                 qPrintable(QStringLiteral("sing-box Clash API did not listen on %1").arg(controllerPort)));

        QNetworkAccessManager apiNetwork;
        apiNetwork.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        const QUrl trafficUrl(QStringLiteral("http://127.0.0.1:%1/traffic").arg(controllerPort));

        QNetworkRequest unauthorizedRequest(trafficUrl);
        unauthorizedRequest.setRawHeader("Authorization", "Bearer invalid-smoke-secret");
        QNetworkReply* unauthorizedReply = apiNetwork.get(unauthorizedRequest);
        QEventLoop unauthorizedLoop;
        connect(unauthorizedReply, &QNetworkReply::finished, &unauthorizedLoop, &QEventLoop::quit);
        QTimer::singleShot(5000, &unauthorizedLoop, &QEventLoop::quit);
        unauthorizedLoop.exec();
        QCOMPARE(unauthorizedReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 401);
        unauthorizedReply->abort();
        unauthorizedReply->deleteLater();

        QNetworkRequest authorizedRequest(trafficUrl);
        authorizedRequest.setRawHeader("Accept", "application/json");
        authorizedRequest.setRawHeader("Authorization", QByteArray("Bearer ") + secret.toUtf8());
        QNetworkReply* apiReply = apiNetwork.get(authorizedRequest);
        QByteArray pending;
        SingBoxTrafficSample sample;
        bool baselineReceived = false;
        bool trafficObserved = false;
        bool dataDone = false;
        QEventLoop baselineLoop;
        QEventLoop trafficLoop;
        QEventLoop* activeLoop = &baselineLoop;
        connect(apiReply, &QIODevice::readyRead, apiReply, [&] {
            pending.append(apiReply->readAll());
            qsizetype newline = pending.indexOf('\n');
            while (newline >= 0) {
                const QByteArray line = pending.left(newline).trimmed();
                pending.remove(0, newline + 1);
                sample = parseSingBoxTrafficSample(line);
                if (sample.valid) {
                    if (!baselineReceived) {
                        baselineReceived = true;
                        if (activeLoop) activeLoop->quit();
                    } else if (sample.upload > 0 || sample.download > 0) {
                        trafficObserved = true;
                        if (dataDone && activeLoop) activeLoop->quit();
                    }
                }
                newline = pending.indexOf('\n');
            }
        });
        connect(apiReply, &QNetworkReply::finished, &baselineLoop, &QEventLoop::quit);
        QTimer::singleShot(6000, &baselineLoop, &QEventLoop::quit);
        baselineLoop.exec();
        QVERIFY2(baselineReceived, "Authenticated sing-box /traffic stream did not produce its baseline sample.");
        QCOMPARE(apiReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
        QVERIFY(!apiReply->isFinished());

        QTcpServer localHttpServer;
        QVERIFY(localHttpServer.listen(QHostAddress::LocalHost, 0));
        const QByteArray payload(512 * 1024, 'x');
        connect(&localHttpServer, &QTcpServer::newConnection, &localHttpServer, [&] {
            while (localHttpServer.hasPendingConnections()) {
                QTcpSocket* socket = localHttpServer.nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, socket, [socket, payload] {
                    if (socket->property("responded").toBool()) {
                        socket->readAll();
                        return;
                    }
                    QByteArray request = socket->property("requestBuffer").toByteArray();
                    request.append(socket->readAll());
                    socket->setProperty("requestBuffer", request);
                    if (!request.contains("\r\n\r\n")) return;
                    socket->setProperty("responded", true);
                    QByteArray response = QByteArrayLiteral("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: ")
                        + QByteArray::number(payload.size())
                        + QByteArrayLiteral("\r\nConnection: close\r\n\r\n")
                        + payload;
                    socket->write(response);
                    socket->flush();
                    socket->disconnectFromHost();
                });
            }
        });

        activeLoop = &trafficLoop;
        QNetworkAccessManager proxyNetwork;
        proxyNetwork.setProxy(QNetworkProxy(QNetworkProxy::HttpProxy,
            QStringLiteral("127.0.0.1"), instance.httpPort));
        const QUrl payloadUrl(QStringLiteral("http://127.0.0.1:%1/payload").arg(localHttpServer.serverPort()));
        QNetworkReply* dataReply = proxyNetwork.get(QNetworkRequest(payloadUrl));
        connect(dataReply, &QNetworkReply::finished, &trafficLoop, [&] {
            dataDone = true;
            if (trafficObserved) trafficLoop.quit();
        });
        connect(apiReply, &QNetworkReply::finished, &trafficLoop, &QEventLoop::quit);
        QTimer::singleShot(15000, &trafficLoop, &QEventLoop::quit);
        trafficLoop.exec();

        QVERIFY2(dataDone, "HTTP request through the sing-box proxy did not finish.");
        QVERIFY2(trafficObserved, "sing-box traffic counters did not increase after proxied payload transfer.");
        QCOMPARE(dataReply->error(), QNetworkReply::NoError);
        QCOMPARE(dataReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
        const QByteArray receivedPayload = dataReply->readAll();
        QCOMPARE(receivedPayload.size(), payload.size());
        QCOMPARE(receivedPayload, payload);

        apiReply->abort();
        apiReply->deleteLater();
        dataReply->deleteLater();
        processManager.stopAll();
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Stopped, 7000);
        QVERIFY(processManager.remove(instance.id));
        QCOMPARE(processManager.count(), 0);
    }
};

QTEST_GUILESS_MAIN(SingBoxTrafficApiSmokeTests)
#include "test_singbox_traffic_api_smoke.moc"
