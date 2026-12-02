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
        server.settingsJson = QStringLiteral(R"({"user":"00000000-0000-0000-0000-000000000001"})");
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
