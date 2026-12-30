#include "application/instance_warp_policy.h"

#include <QtTest>

using namespace coredeck;

namespace {

Server makeServer(const QString& name, const QString& protocol, const QString& settingsJson,
                  const QUuid& profileId, bool enabled = true) {
    Server server;
    server.id = QUuid::createUuid();
    server.profileId = profileId;
    server.name = name;
    server.protocol = protocol;
    server.address = QStringLiteral("example.com");
    server.port = 443;
    server.settingsJson = settingsJson;
    server.enabled = enabled;
    return server;
}

} // namespace

class InstanceWarpPolicyTests final : public QObject {
    Q_OBJECT
private slots:
    void identifiesManagedWarpServer() {
        const QUuid profileId = QUuid::createUuid();
        const Server managed = makeServer(QStringLiteral("Cloudflare WARP"), QStringLiteral("masque"),
                                          QStringLiteral(R"({"warpManaged":true})"), profileId);
        const Server manualMasque = makeServer(QStringLiteral("Self-hosted MASQUE"), QStringLiteral("masque"),
                                               QStringLiteral(R"({"host":"a.example.com"})"), profileId);
        const Server plain = makeServer(QStringLiteral("VLESS"), QStringLiteral("vless"), QStringLiteral("{}"), profileId);

        QVERIFY(instance_warp::isManagedWarpServer(managed));
        QVERIFY(!instance_warp::isManagedWarpServer(manualMasque));
        QVERIFY(!instance_warp::isManagedWarpServer(plain));
        QVERIFY(instance_warp::findManagedWarpServer({manualMasque, managed, plain}).has_value());
        QVERIFY(!instance_warp::findManagedWarpServer({manualMasque, plain}).has_value());
    }

    void requiresSingBoxCoreRegistrationAndRuntime() {
        Instance instance;
        const auto wrongCore = instance_warp::checkEligibility(instance, true, true);
        QVERIFY(!wrongCore);
        QVERIFY(wrongCore.error.contains(QStringLiteral("sing-box")));

        Instance singBoxInstance;
        singBoxInstance.coreType = CoreType::SingBox;
        singBoxInstance.profileId = QUuid::createUuid();
        QVERIFY(!instance_warp::checkEligibility(singBoxInstance, false, true));
        QVERIFY(!instance_warp::checkEligibility(singBoxInstance, true, false));
        QVERIFY(instance_warp::checkEligibility(singBoxInstance, true, true));
    }

    void rejectsRawConfigOverride() {
        Instance instance;
        instance.coreType = CoreType::SingBox;
        instance.profileId = QUuid::createUuid();
        instance.rawConfig = QStringLiteral(R"({"inbounds":[]})");
        const auto eligibility = instance_warp::checkEligibility(instance, true, true);
        QVERIFY(!eligibility);
        QVERIFY(eligibility.error.contains(QStringLiteral("generated configuration")));
    }

    void prependsWarpAsEntryHop() {
        const QUuid profileId = QUuid::createUuid();
        const Server warp = makeServer(QStringLiteral("Cloudflare WARP"), QStringLiteral("masque"),
                                       QStringLiteral(R"({"warpManaged":true})"), profileId);
        const Server exit = makeServer(QStringLiteral("Exit"), QStringLiteral("trojan"), QStringLiteral("{}"), profileId);
        Instance instance;
        instance.profileId = profileId;
        instance.coreType = CoreType::SingBox;
        instance.warpEnabled = true;
        instance.serverId = exit.id;

        const auto result = instance_warp::resolveInstanceServers({warp, exit}, instance, warp);
        QVERIFY(result.ok());
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.first().id, warp.id);
        QCOMPARE(result.servers.last().id, exit.id);
    }

    void keepsWarpOutOfTheHopsWhenItIsTheSelection() {
        const QUuid profileId = QUuid::createUuid();
        const Server warp = makeServer(QStringLiteral("Cloudflare WARP"), QStringLiteral("masque"),
                                       QStringLiteral(R"({"warpManaged":true})"), profileId);
        Instance instance;
        instance.profileId = profileId;
        instance.coreType = CoreType::SingBox;
        instance.warpEnabled = true;
        instance.serverId = warp.id;

        const auto result = instance_warp::resolveInstanceServers({warp}, instance, warp);
        QVERIFY(result.ok());
        QCOMPARE(result.servers.size(), 1);
        QCOMPARE(result.servers.first().id, warp.id);
    }

    void noDuplicateWarpHopForExistingChains() {
        const QUuid profileId = QUuid::createUuid();
        const Server warp = makeServer(QStringLiteral("Cloudflare WARP"), QStringLiteral("masque"),
                                       QStringLiteral(R"({"warpManaged":true})"), profileId);
        const Server exit = makeServer(QStringLiteral("Exit"), QStringLiteral("trojan"), QStringLiteral("{}"), profileId);
        const Server chain = makeServer(QStringLiteral("WARP chain"), QStringLiteral("chain"),
            QString::fromUtf8(QJsonDocument(QJsonObject{{
                QStringLiteral("serverIds"), QJsonArray{warp.id.toString(QUuid::WithoutBraces),
                                                        exit.id.toString(QUuid::WithoutBraces)}}})
                .toJson(QJsonDocument::Compact)), profileId);
        Instance instance;
        instance.profileId = profileId;
        instance.coreType = CoreType::SingBox;
        instance.warpEnabled = true;
        instance.serverId = chain.id;

        const auto result = instance_warp::resolveInstanceServers({warp, exit, chain}, instance, warp);
        QVERIFY(result.ok());
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.first().id, warp.id);
        QCOMPARE(result.servers.last().id, exit.id);
    }

    void directRoutingIsUnchangedWhenWarpIsDisabled() {
        const QUuid profileId = QUuid::createUuid();
        const Server warp = makeServer(QStringLiteral("Cloudflare WARP"), QStringLiteral("masque"),
                                       QStringLiteral(R"({"warpManaged":true})"), profileId);
        const Server exit = makeServer(QStringLiteral("Exit"), QStringLiteral("trojan"), QStringLiteral("{}"), profileId);
        Instance instance;
        instance.profileId = profileId;
        instance.coreType = CoreType::Xray;
        instance.warpEnabled = false;
        instance.serverId = exit.id;

        const auto result = instance_warp::resolveInstanceServers({warp, exit}, instance, warp);
        QVERIFY(result.ok());
        QCOMPARE(result.servers.size(), 1);
        QCOMPARE(result.servers.first().id, exit.id);
    }

    void warpLeadsAndInstanceServersKeepTheirOrder() {
        const QUuid profileId = QUuid::createUuid();
        const Server warp = makeServer(QStringLiteral("Cloudflare WARP"), QStringLiteral("masque"),
                                       QStringLiteral(R"({"warpManaged":true})"), profileId);
        const Server first = makeServer(QStringLiteral("Relay"), QStringLiteral("hysteria2"), QStringLiteral("{}"), profileId);
        const Server second = makeServer(QStringLiteral("Exit"), QStringLiteral("anytls"), QStringLiteral("{}"), profileId);
        const Server chain = makeServer(QStringLiteral("Relay -> Exit"), QStringLiteral("chain"),
            QString::fromUtf8(QJsonDocument(QJsonObject{{
                QStringLiteral("serverIds"), QJsonArray{first.id.toString(QUuid::WithoutBraces),
                                                       second.id.toString(QUuid::WithoutBraces)}}})
                .toJson(QJsonDocument::Compact)), profileId);
        Instance instance;
        instance.profileId = profileId;
        instance.coreType = CoreType::SingBox;
        instance.warpEnabled = true;
        instance.serverId = chain.id;

        const auto result = instance_warp::resolveInstanceServers({warp, first, second, chain}, instance, warp);
        QVERIFY(result.ok());
        QCOMPARE(result.servers.size(), 3);
        QCOMPARE(result.servers.at(0).id, warp.id);
        QCOMPARE(result.servers.at(1).id, first.id);
        QCOMPARE(result.servers.at(2).id, second.id);
    }

    void rejectsDisabledManagedWarpServer() {
        const QUuid profileId = QUuid::createUuid();
        const Server warp = makeServer(QStringLiteral("Cloudflare WARP"), QStringLiteral("masque"),
                                       QStringLiteral(R"({"warpManaged":true})"), profileId, false);
        const Server exit = makeServer(QStringLiteral("Exit"), QStringLiteral("trojan"), QStringLiteral("{}"), profileId);
        Instance instance;
        instance.profileId = profileId;
        instance.coreType = CoreType::SingBox;
        instance.warpEnabled = true;
        instance.serverId = exit.id;
        const auto result = instance_warp::resolveInstanceServers({warp, exit}, instance, warp);
        QVERIFY(!result.ok());
        QVERIFY(result.error.contains(QStringLiteral("disabled")));
    }
};

QTEST_APPLESS_MAIN(InstanceWarpPolicyTests)
#include "test_instance_warp_policy.moc"
