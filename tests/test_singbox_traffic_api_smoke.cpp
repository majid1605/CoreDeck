#include "core/singbox_adapter.h"
#include "core/singbox_config_builder.h"
#include "core/singbox_traffic_parser.h"
#include "runtime/core_process_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTemporaryDir>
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
    void streamsAuthenticatedTrafficFromLiveSingBox() {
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
        server.address = QStringLiteral("hy.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"password":"smoke-password","sni":"traffic.example.org"})");

        const QString secret = QUuid::createUuid().toString(QUuid::WithoutBraces)
            + QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto built = SingBoxConfigBuilder().build(instance, server, secret);
        QVERIFY2(built.ok, qPrintable(built.error));

        const QString configPath = directory.filePath(QStringLiteral("sing-box.json"));
        QFile config(configPath);
        QVERIFY(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray configBytes = built.document.toJson(QJsonDocument::Indented);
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

        QNetworkAccessManager network;
        network.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        const QUrl trafficUrl(QStringLiteral("http://127.0.0.1:%1/traffic").arg(controllerPort));

        QNetworkRequest unauthorizedRequest(trafficUrl);
        unauthorizedRequest.setRawHeader("Authorization", "Bearer invalid-smoke-secret");
        QNetworkReply* unauthorizedReply = network.get(unauthorizedRequest);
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
        QNetworkReply* reply = network.get(authorizedRequest);
        QByteArray pending;
        SingBoxTrafficSample sample;
        QEventLoop streamLoop;
        connect(reply, &QIODevice::readyRead, &streamLoop, [&] {
            pending.append(reply->readAll());
            qsizetype newline = pending.indexOf('\n');
            while (newline >= 0) {
                const QByteArray line = pending.left(newline).trimmed();
                pending.remove(0, newline + 1);
                sample = parseSingBoxTrafficSample(line);
                if (sample.valid) {
                    streamLoop.quit();
                    return;
                }
                newline = pending.indexOf('\n');
            }
        });
        connect(reply, &QNetworkReply::finished, &streamLoop, &QEventLoop::quit);
        QTimer::singleShot(8000, &streamLoop, &QEventLoop::quit);
        streamLoop.exec();

        QCOMPARE(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
        QVERIFY2(sample.valid, "Authenticated sing-box /traffic stream did not produce a valid sample.");
        reply->abort();
        reply->deleteLater();

        processManager.stopAll();
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Stopped, 7000);
        QVERIFY(processManager.remove(instance.id));
        QCOMPARE(processManager.count(), 0);
    }
};

QTEST_GUILESS_MAIN(SingBoxTrafficApiSmokeTests)
#include "test_singbox_traffic_api_smoke.moc"
