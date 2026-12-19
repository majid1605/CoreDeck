#include "application/instance_dependency_graph.h"

#include <QtTest>

using namespace coredeck;

class InstanceDependencyGraphTest final : public QObject {
    Q_OBJECT
private slots:
    void ordersUpstreamInstancesBeforeDependents() {
        Instance a; a.id = QUuid::createUuid();
        Instance b; b.id = QUuid::createUuid();
        Instance c; c.id = QUuid::createUuid();
        const auto result = resolveInstanceStartOrder({a, b, c},
            {{a.id, {b.id}}, {b.id, {c.id}}}, a.id);
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.startOrder, QList<QUuid>({c.id, b.id}));
    }

    void rejectsSelfAndMultiNodeCycles() {
        Instance a; a.id = QUuid::createUuid();
        Instance b; b.id = QUuid::createUuid();
        auto result = resolveInstanceStartOrder({a, b}, {{a.id, {a.id}}}, a.id);
        QVERIFY(!result.ok());
        QVERIFY(result.error.contains("Circular"));
        result = resolveInstanceStartOrder({a, b}, {{a.id, {b.id}}, {b.id, {a.id}}}, a.id);
        QVERIFY(!result.ok());
        QVERIFY(result.error.contains("Circular"));
    }

    void rejectsMissingDependency() {
        Instance a; a.id = QUuid::createUuid();
        const auto result = resolveInstanceStartOrder({a}, {{a.id, {QUuid::createUuid()}}}, a.id);
        QVERIFY(!result.ok());
        QVERIFY(result.error.contains("missing"));
    }

    void stopsDependentsBeforeTheirUpstreamDependencies() {
        Instance a; a.id = QUuid::createUuid();
        Instance b; b.id = QUuid::createUuid();
        Instance c; c.id = QUuid::createUuid();
        Instance d; d.id = QUuid::createUuid();
        const QList<Instance> instances{a, b, c, d};
        const QHash<QUuid, QList<QUuid>> dependencies{
            {a.id, {b.id}}, {b.id, {c.id}}, {d.id, {b.id}}
        };
        const auto result = resolveInstanceStopOrder(instances, dependencies);
        QVERIFY2(result.ok(), qPrintable(result.errors.join(QStringLiteral("; "))));
        QCOMPARE(result.stopOrder, QList<QUuid>({d.id, a.id, b.id, c.id}));
        const QSet<QUuid> dependents = collectDependentInstanceIds(instances, dependencies, b.id);
        QCOMPARE(dependents, QSet<QUuid>({a.id, b.id, d.id}));
    }

    void invalidGraphNeverProducesPartialStopOrder() {
        Instance a; a.id = QUuid::createUuid();
        Instance b; b.id = QUuid::createUuid();
        Instance c; c.id = QUuid::createUuid();
        const auto result = resolveInstanceStopOrder(
            {a, b, c},
            {{a.id, {b.id}}, {b.id, {a.id}}});
        QVERIFY(!result.ok());
        QVERIFY(!result.errors.isEmpty());
        QVERIFY(result.stopOrder.isEmpty());
    }

    void rejectsDialThroughServerCycles() {
        Instance instance; instance.id = QUuid::createUuid();
        Server first; first.id = QUuid::createUuid();
        Server second; second.id = QUuid::createUuid();
        first.protocol = QStringLiteral("socks");
        second.protocol = QStringLiteral("socks");
        first.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        second.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("dialerServerIds"), QJsonArray{first.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        instance.serverId = first.id;
        const auto result = collectServerInstanceDependencies({first, second}, instance);
        QVERIFY(!result.error.isEmpty());
    }

    void collectsCoreDeckSocksReferencesFromChainAndDialers() {
        Instance instance; instance.id = QUuid::createUuid();
        Profile profile;
        Server chain; chain.id = QUuid::createUuid(); chain.profileId = profile.id;
        chain.protocol = QStringLiteral("chain");
        Server hop; hop.id = QUuid::createUuid(); hop.profileId = profile.id;
        hop.protocol = QStringLiteral("socks");
        const QUuid target = QUuid::createUuid();
        hop.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("coreDeckInstanceId"), target.toString(QUuid::WithoutBraces)}}).toJson(QJsonDocument::Compact));
        chain.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("serverIds"), QJsonArray{hop.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        instance.serverId = chain.id;
        const auto result = collectServerInstanceDependencies({chain, hop}, instance);
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QCOMPARE(result.instanceIds, QList<QUuid>({target}));
    }
};

QTEST_APPLESS_MAIN(InstanceDependencyGraphTest)
#include "test_instance_dependency_graph.moc"
