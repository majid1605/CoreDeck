#include "core/xray_adapter.h"
#include "core/xray_config_builder.h"
#include "runtime/core_process_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QTcpSocket>
#include <QTest>

using namespace coredeck;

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
