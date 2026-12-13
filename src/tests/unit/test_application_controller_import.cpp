#include "ui/application_controller.h"
#include "infrastructure/storage_paths.h"
#include "infrastructure/profile_repository.h"
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QtTest>

class ApplicationControllerImportTests final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        // Set up a temporary data directory for testing
        temporary_.reset(new QTemporaryDir());
        QVERIFY(temporary_->isValid());
        qputenv("COREDECK_PORTABLE_DATA_DIR", temporary_->path().toUtf8());
        QCoreApplication::setOrganizationName("CoreDeckTest");
        QCoreApplication::setApplicationName("ApplicationControllerImportTest");
    }

    void cleanupTestCase() {
        qunsetenv("COREDECK_PORTABLE_DATA_DIR");
        temporary_.reset();
    }

    void importsXrayConfigWithChainDependencies() {
        // Create ApplicationController (this will initialize the database)
        coredeck::ApplicationController controller;

        // Wait for initialization
        QTest::qWait(100);

        // Create a profile first
        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        // Signal is emitted synchronously, so check count directly
        QVERIFY2(profileSpy.count() > 0, "addProfile did not emit operationCompleted signal");
        QCOMPARE(profileSpy.first().at(0).toBool(), true);
        QVERIFY(profileSpy.first().at(1).toString().contains("Profile"));

        // Get the created profile ID - find the newly created profile (last one by name)
        const auto profiles = controller.profiles();
        QVERIFY2(!profiles.isEmpty(), "No profiles after addProfile");
        const QString profileId = profiles.last().toMap().value("id").toString();
        QVERIFY(!profileId.isEmpty());

        // Create an Xray config with dialerProxy chain: dialer -> proxy
        const QString xrayConfig = R"({
            "outbounds": [
                {
                    "tag": "dialer",
                    "protocol": "socks",
                    "settings": {
                        "servers": [{
                            "address": "127.0.0.1",
                            "port": 1080
                        }]
                    }
                },
                {
                    "tag": "proxy",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "example.com",
                            "port": 443,
                            "users": [{
                                "id": "11111111-1111-4111-8111-111111111111",
                                "flow": "xtls-rprx-vision"
                            }]
                        }]
                    },
                    "streamSettings": {
                        "network": "tcp",
                        "security": "tls",
                        "sockopt": {
                            "dialerProxy": "dialer"
                        },
                        "tlsSettings": {
                            "serverName": "example.com"
                        }
                    }
                }
            ]
        })";

        // Import the Xray config
        QSignalSpy importSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.importXrayConfig(profileId, xrayConfig);
        QCoreApplication::processEvents();
        QVERIFY2(importSpy.count() > 0, "importXrayConfig did not emit operationCompleted signal");

        // Check the result message
        const auto importArgs = importSpy.takeFirst();
        QVERIFY(importArgs[0].toBool()); // success
        const QString message = importArgs[1].toString();
        qDebug() << "Import message:" << message;
        QVERIFY(message.contains("Imported 2 server(s)"));
        QVERIFY(message.contains("created 1 chain(s)"));

        // Verify servers were created
        const auto servers = controller.getProfileServersFromUi(profileId);
        QCOMPARE(servers.size(), 3); // 2 servers + 1 chain

        // Find the chain server
        int chainCount = 0;
        int regularServerCount = 0;
        for (const auto& serverVar : servers) {
            const auto serverMap = serverVar.toMap();
            if (serverMap.value("protocol").toString() == "chain") {
                chainCount++;
                const auto settings = QJsonDocument::fromJson(
                    serverMap.value("settingsJson").toString().toUtf8()).object();
                const auto serverIds = settings.value("serverIds").toArray();
                QCOMPARE(serverIds.size(), 2);
                // First hop should be dialer (socks), second should be proxy (vless)
                QVERIFY(!serverIds[0].toString().isEmpty());
                QVERIFY(!serverIds[1].toString().isEmpty());
            } else {
                regularServerCount++;
            }
        }
        QCOMPARE(chainCount, 1);
        QCOMPARE(regularServerCount, 2);
    }

    void importsXrayConfigWithoutDependencies() {
        // Create ApplicationController
        coredeck::ApplicationController controller;
        QTest::qWait(100);

        // Create a profile
        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        QVERIFY2(profileSpy.count() > 0, "addProfile did not emit operationCompleted signal");
        QCOMPARE(profileSpy.first().at(0).toBool(), true);

        // Get the created profile ID - find the newly created profile (last one by name)
        const auto profiles = controller.profiles();
        QVERIFY2(!profiles.isEmpty(), "No profiles after addProfile");
        const QString profileId = profiles.last().toMap().value("id").toString();
        QVERIFY(!profileId.isEmpty());

        // Create an Xray config WITHOUT dialerProxy dependencies
        const QString xrayConfig = R"({
            "outbounds": [
                {
                    "tag": "proxy1",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "server1.com",
                            "port": 443,
                            "users": [{"id": "11111111-1111-4111-8111-111111111111"}]
                        }]
                    }
                },
                {
                    "tag": "proxy2",
                    "protocol": "vmess",
                    "settings": {
                        "vnext": [{
                            "address": "server2.com",
                            "port": 8080,
                            "users": [{"id": "22222222-2222-4222-8222-222222222222"}]
                        }]
                    }
                }
            ]
        })";

        // Import the Xray config
        QSignalSpy importSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.importXrayConfig(profileId, xrayConfig);
        QCoreApplication::processEvents();
        QVERIFY2(importSpy.count() > 0, "importXrayConfig did not emit operationCompleted signal");

        const auto importArgs = importSpy.takeFirst();
        QVERIFY(importArgs[0].toBool());
        const QString message = importArgs[1].toString();
        qDebug() << "Import message:" << message;
        QVERIFY(message.contains("Imported 2 server(s)"));
        QVERIFY(!message.contains("created")); // No chains should be created

        // Verify servers were created (no chain)
        const auto servers = controller.getProfileServersFromUi(profileId);
        QCOMPARE(servers.size(), 2);

        for (const auto& serverVar : servers) {
            const auto serverMap = serverVar.toMap();
            QVERIFY(serverMap.value("protocol").toString() != "chain");
        }
    }

    void importsXrayConfigWithMultipleChains() {
        // Create ApplicationController
        coredeck::ApplicationController controller;
        QTest::qWait(100);

        // Create a profile
        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        QVERIFY2(profileSpy.count() > 0, "addProfile did not emit operationCompleted signal");
        QCOMPARE(profileSpy.first().at(0).toBool(), true);

        // Get the created profile ID - find the newly created profile (last one by name)
        const auto profiles = controller.profiles();
        QVERIFY2(!profiles.isEmpty(), "No profiles after addProfile");
        const QString profileId = profiles.last().toMap().value("id").toString();
        QVERIFY(!profileId.isEmpty());

        // Create an Xray config with TWO independent chains
        const QString xrayConfig = R"({
            "outbounds": [
                {
                    "tag": "dialer1",
                    "protocol": "socks",
                    "settings": {"servers": [{"address": "127.0.0.1", "port": 1080}]}
                },
                {
                    "tag": "proxy1",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "server1.com",
                            "port": 443,
                            "users": [{"id": "11111111-1111-4111-8111-111111111111"}]
                        }]
                    },
                    "streamSettings": {"sockopt": {"dialerProxy": "dialer1"}}
                },
                {
                    "tag": "dialer2",
                    "protocol": "http",
                    "settings": {"servers": [{"address": "127.0.0.1", "port": 8080}]}
                },
                {
                    "tag": "proxy2",
                    "protocol": "trojan",
                    "settings": {
                        "servers": [{
                            "address": "server2.com",
                            "port": 443,
                            "password": "pwd"
                        }]
                    },
                    "streamSettings": {"sockopt": {"dialerProxy": "dialer2"}}
                },
                {
                    "tag": "standalone",
                    "protocol": "shadowsocks",
                    "settings": {
                        "servers": [{
                            "address": "server3.com",
                            "port": 8388,
                            "method": "aes-256-gcm",
                            "password": "pwd"
                        }]
                    }
                }
            ]
        })";

        // Import the Xray config
        QSignalSpy importSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.importXrayConfig(profileId, xrayConfig);
        QCoreApplication::processEvents();
        QVERIFY2(importSpy.count() > 0, "importXrayConfig did not emit operationCompleted signal");

        const auto importArgs = importSpy.takeFirst();
        if (!importArgs[0].toBool()) {
            qDebug() << "Import FAILED:" << importArgs[1].toString();
        }
        QVERIFY(importArgs[0].toBool());
        const QString message = importArgs[1].toString();
        qDebug() << "Import message:" << message;
        QVERIFY(message.contains("Imported 5 server(s)"));
        QVERIFY(message.contains("created 2 chain(s)"));

        // Verify servers: 5 regular + 2 chains = 7 total
        const auto servers = controller.getProfileServersFromUi(profileId);
        QCOMPARE(servers.size(), 7);

        int chainCount = 0;
        for (const auto& serverVar : servers) {
            const auto serverMap = serverVar.toMap();
            if (serverMap.value("protocol").toString() == "chain") {
                chainCount++;
            }
        }
        QCOMPARE(chainCount, 2);
    }

private:
    std::unique_ptr<QTemporaryDir> temporary_;
};

QTEST_GUILESS_MAIN(ApplicationControllerImportTests)
#include "test_application_controller_import.moc"