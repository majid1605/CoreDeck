#include "core/chain_server_resolver.h"

#include <QJsonObject>
#include <QtTest>

using namespace coredeck;

class ChainServerResolverTests final : public QObject {
    Q_OBJECT
private:
    static Server node(const QUuid& profileId, const QByteArray& key, const QString& name) {
        Server server;
        server.id = QUuid::createUuidV5(profileId, key);
        server.profileId = profileId;
        server.name = name;
        server.protocol = QStringLiteral("vless");
        server.address = name.toLower() + QStringLiteral(".example.net");
        server.port = 443;
        server.settingsJson = QStringLiteral("{}");
        return server;
    }

    static Server chain(const QUuid& profileId, const QList<QUuid>& ids) {
        Server result;
        result.profileId = profileId;
        result.name = QStringLiteral("Test route");
        result.protocol = QStringLiteral("chain");
        result.address = QStringLiteral("chain");
        result.port = 1;
        QJsonArray array;
        for (const auto& id : ids) array.append(id.toString(QUuid::WithoutBraces));
        result.settingsJson = QString::fromUtf8(
            QJsonDocument(QJsonObject{{QStringLiteral("serverIds"), array}}).toJson(QJsonDocument::Compact));
        return result;
    }

private slots:
    void resolvesValidOrderedChain() {
        const QUuid profileId = QUuid::createUuid();
        const Server first = node(profileId, QByteArray("first"), QStringLiteral("First"));
        const Server second = node(profileId, QByteArray("second"), QStringLiteral("Second"));
        const auto result = resolveChainServers({first, second}, chain(profileId, {first.id, second.id}));
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.at(0).id, first.id);
        QCOMPARE(result.servers.at(1).id, second.id);
    }

    void rejectsMissingDuplicateDisabledAndNestedHops() {
        const QUuid profileId = QUuid::createUuid();
        const Server first = node(profileId, QByteArray("first"), QStringLiteral("First"));
        const Server second = node(profileId, QByteArray("second"), QStringLiteral("Second"));
        const QUuid missing = QUuid::createUuid();
        QVERIFY(!resolveChainServers({first}, chain(profileId, {first.id, missing})).ok());
        QVERIFY(!resolveChainServers({first}, chain(profileId, {first.id, first.id})).ok());
        Server disabled = second; disabled.enabled = false;
        QVERIFY(!resolveChainServers({first, disabled}, chain(profileId, {first.id, second.id})).ok());
        Server nested = chain(profileId, {first.id, second.id});
        QVERIFY(!resolveChainServers({first, nested}, chain(profileId, {first.id, nested.id})).ok());
    }

    void rejectsCrossProfileAndMalformedDefinitions() {
        const QUuid profileId = QUuid::createUuid();
        const QUuid otherProfileId = QUuid::createUuid();
        const Server foreign = node(otherProfileId, QByteArray("foreign"), QStringLiteral("Foreign"));
        QVERIFY(!resolveChainServers({foreign}, chain(profileId, {foreign.id, QUuid::createUuid()})).ok());
        Server malformed = chain(profileId, {});
        malformed.settingsJson = QStringLiteral("{");
        QVERIFY(!resolveChainServers({}, malformed).ok());
    }

    void resolvesPerServerDialThroughHopsInOrder() {
        const QUuid profileId = QUuid::createUuid();
        const Server first = node(profileId, QByteArray("dialer-first"), QStringLiteral("First"));
        const Server second = node(profileId, QByteArray("dialer-second"), QStringLiteral("Second"));
        Server target = node(profileId, QByteArray("target"), QStringLiteral("Target"));
        const QJsonArray ids{
            first.id.toString(QUuid::WithoutBraces),
            second.id.toString(QUuid::WithoutBraces)
        };
        target.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), ids}
        }).toJson(QJsonDocument::Compact));
        const auto result = resolveChainServers({first, second, target}, target);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 3);
        QCOMPARE(result.servers.at(0).id, first.id);
        QCOMPARE(result.servers.at(1).id, second.id);
        QCOMPARE(result.servers.at(2).id, target.id);
    }

    void resolvesSingleHopSavedChainAndInstanceSelection() {
        const QUuid profileId = QUuid::createUuid();
        const Server first = node(profileId, QByteArray("single-hop"), QStringLiteral("Single"));
        const auto chainResult = resolveChainServers({first}, chain(profileId, {first.id}));
        QVERIFY2(chainResult.ok(), qPrintable(chainResult.error));
        QCOMPARE(chainResult.servers.size(), 1);
        QCOMPARE(chainResult.servers.first().id, first.id);

        Instance instance;
        instance.name = QStringLiteral("Test Instance");
        instance.profileId = profileId;
        instance.serverId = first.id;
        const auto instanceResult = resolveInstanceServers({first}, instance);
        QVERIFY2(instanceResult.ok(), qPrintable(instanceResult.error));
        QCOMPARE(instanceResult.servers.size(), 1);
        QCOMPARE(instanceResult.servers.first().id, first.id);

        instance.serverId = QUuid();
        instance.chainServerIds = {first.id};
        const auto legacyChainResult = resolveInstanceServers({first}, instance);
        QVERIFY2(legacyChainResult.ok(), qPrintable(legacyChainResult.error));
        QCOMPARE(legacyChainResult.servers.size(), 1);
    }

    void resolvesInstanceWithChainServerIdsFromChainSelection() {
        const QUuid profileId = QUuid::createUuid();
        const Server entry = node(profileId, QByteArray("entry"), QStringLiteral("Entry"));
        const Server exit = node(profileId, QByteArray("exit"), QStringLiteral("Exit"));

        // Create a chain server (protocol="chain") with entry and exit as hops
        Server chainServer = chain(profileId, {entry.id, exit.id});
        chainServer.id = QUuid::createUuidV5(profileId, QByteArray("chain-server"));

        // Simulate instance with chainServerIds populated from chain server selection
        Instance instance;
        instance.name = QStringLiteral("Chained Instance");
        instance.profileId = profileId;
        instance.serverId = chainServer.id; // Chain server ID kept for UI
        instance.chainServerIds = {entry.id, exit.id}; // Populated from chain server's settingsJson

        const auto result = resolveInstanceServers({chainServer, entry, exit}, instance);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.at(0).id, entry.id);
        QCOMPARE(result.servers.at(1).id, exit.id);
    }

    void selectedChainIdWinsOverStaleCopiedHopSnapshot() {
        const QUuid profileId = QUuid::createUuid();
        const Server first = node(profileId, QByteArray("current-first"), QStringLiteral("Current first"));
        const Server second = node(profileId, QByteArray("current-second"), QStringLiteral("Current second"));
        const Server stale = node(profileId, QByteArray("stale-hop"), QStringLiteral("Stale hop"));
        Server selectedChain = chain(profileId, {first.id, second.id});
        selectedChain.id = QUuid::createUuidV5(profileId, QByteArray("selected-chain"));

        Instance instance;
        instance.name = QStringLiteral("Restarted instance");
        instance.profileId = profileId;
        instance.serverId = selectedChain.id;
        instance.chainServerIds = {first.id, stale.id};

        const auto result = resolveInstanceServers({selectedChain, first, second, stale}, instance);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.at(0).id, first.id);
        QCOMPARE(result.servers.at(1).id, second.id);
    }

    void resolvesInstanceWithChainServerIdsAndDialThroughHops() {
        const QUuid profileId = QUuid::createUuid();
        const Server dialer = node(profileId, QByteArray("dialer"), QStringLiteral("Dialer"));
        Server entry = node(profileId, QByteArray("entry"), QStringLiteral("Entry"));
        const Server exit = node(profileId, QByteArray("exit"), QStringLiteral("Exit"));

        // Entry server has dialerServerIds pointing to dialer
        entry.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{dialer.id.toString(QUuid::WithoutBraces)}}
        }).toJson(QJsonDocument::Compact));

        Server chainServer = chain(profileId, {entry.id, exit.id});
        chainServer.id = QUuid::createUuidV5(profileId, QByteArray("chain-server"));

        Instance instance;
        instance.name = QStringLiteral("Chained Instance with Dialer");
        instance.profileId = profileId;
        instance.serverId = chainServer.id;
        instance.chainServerIds = {entry.id, exit.id};

        const auto result = resolveInstanceServers({chainServer, dialer, entry, exit}, instance);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 3);
        QCOMPARE(result.servers.at(0).id, dialer.id);
        QCOMPARE(result.servers.at(1).id, entry.id);
        QCOMPARE(result.servers.at(2).id, exit.id);
    }

    void rejectsDialThroughCyclesAndMissingHops() {
        const QUuid profileId = QUuid::createUuid();
        Server first = node(profileId, QByteArray("cycle-first"), QStringLiteral("First"));
        Server target = node(profileId, QByteArray("cycle-target"), QStringLiteral("Target"));
        first.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{target.id.toString(QUuid::WithoutBraces)}}
        }).toJson(QJsonDocument::Compact));
        target.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{first.id.toString(QUuid::WithoutBraces)}}
        }).toJson(QJsonDocument::Compact));
        QVERIFY(!resolveChainServers({first, target}, target).ok());

        target.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{QUuid::createUuid().toString(QUuid::WithoutBraces)}}
        }).toJson(QJsonDocument::Compact));
        QVERIFY(!resolveChainServers({first, target}, target).ok());
    }

    void resolvesLegacyServerWithEmptySettingsJson() {
        const QUuid profileId = QUuid::createUuid();
        Server server = node(profileId, QByteArray("legacy-empty-settings"), QStringLiteral("Legacy"));
        server.settingsJson.clear();

        const auto result = resolveChainServers({server}, server);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 1);
        QCOMPARE(result.servers.first().id, server.id);
    }

    void resolvesImportedOutboundDependenciesWhenSelectingTheOutboundDirectly() {
        const QUuid profileId = QUuid::createUuid();
        const Server entry = node(profileId, QByteArray("imported-entry"), QStringLiteral("Imported entry"));
        Server exit = node(profileId, QByteArray("imported-exit"), QStringLiteral("Imported exit"));
        exit.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{entry.id.toString(QUuid::WithoutBraces)}}
        }).toJson(QJsonDocument::Compact));

        const auto result = resolveChainServers({entry, exit}, exit);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.at(0).id, entry.id);
        QCOMPARE(result.servers.at(1).id, exit.id);
    }

    void explicitImportedChainDoesNotDuplicateItsAlreadyListedDependencies() {
        const QUuid profileId = QUuid::createUuid();
        const Server entry = node(profileId, QByteArray("explicit-entry"), QStringLiteral("Entry"));
        Server exit = node(profileId, QByteArray("explicit-exit"), QStringLiteral("Exit"));
        exit.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{entry.id.toString(QUuid::WithoutBraces)}}
        }).toJson(QJsonDocument::Compact));
        const Server selectedChain = chain(profileId, {entry.id, exit.id});

        const auto result = resolveChainServers({entry, exit}, selectedChain);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.at(0).id, entry.id);
        QCOMPARE(result.servers.at(1).id, exit.id);
    }

    void rejectsExplicitChainThatListsExitBeforeItsDialer() {
        const QUuid profileId = QUuid::createUuid();
        const Server entry = node(profileId, QByteArray("reversed-entry"), QStringLiteral("Entry"));
        Server exit = node(profileId, QByteArray("reversed-exit"), QStringLiteral("Exit"));
        exit.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{entry.id.toString(QUuid::WithoutBraces)}}
        }).toJson(QJsonDocument::Compact));
        const Server reversed = chain(profileId, {exit.id, entry.id});

        const auto result = resolveChainServers({entry, exit}, reversed);
        QVERIFY(!result.ok());
        QVERIFY(result.error.contains(QStringLiteral("not ordered from entry to exit")));
    }

    void materializesDynamicCoreDeckSocksEndpoint() {
        const QUuid profileId = QUuid::createUuid();
        const QUuid targetInstanceId = QUuid::createUuid();
        Server socks = node(profileId, QByteArray("instance-socks"), QStringLiteral("Tor upstream"));
        socks.protocol = QStringLiteral("socks");
        socks.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("coreDeckInstanceId"), targetInstanceId.toString(QUuid::WithoutBraces)}
        }).toJson(QJsonDocument::Compact));

        const ServerMaterializer materialize = [targetInstanceId](Server& server, QString* error) {
            const QJsonObject settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
            if (settings.value(QStringLiteral("coreDeckInstanceId")).toString()
                != targetInstanceId.toString(QUuid::WithoutBraces)) return true;
            Q_UNUSED(error);
            server.address = QStringLiteral("127.0.0.1");
            server.port = 19050;
            server.protocol = QStringLiteral("socks");
            return true;
        };
        const auto result = resolveChainServers({socks}, socks, materialize);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 1);
        QCOMPARE(result.servers.first().address, QStringLiteral("127.0.0.1"));
        QCOMPARE(result.servers.first().port, quint16(19050));
        QCOMPARE(result.servers.first().protocol, QStringLiteral("socks"));
    }

    void resolvesSingleServerWithoutRewritingIt() {
        const QUuid profileId = QUuid::createUuid();
        const Server server = node(profileId, QByteArray("single"), QStringLiteral("Single"));
        const auto result = resolveChainServers({server}, server);
        QVERIFY(result.ok());
        QCOMPARE(result.servers.size(), 1);
        QCOMPARE(result.servers.first().id, server.id);
    }
};

QTEST_GUILESS_MAIN(ChainServerResolverTests)
#include "test_chain_server_resolver.moc"
