#include "infrastructure/profile_repository.h"
#include <QTemporaryDir>
#include <QTest>
using namespace coredeck;
class ProfileRepositoryTests final : public QObject {
    Q_OBJECT
private slots:
    void storesIndependentProfilesAndServers() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("profiles.sqlite")));
        QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile europe;europe.name=QStringLiteral("Europe");Profile asia;asia.name=QStringLiteral("Asia");
        QVERIFY(repository.saveProfile(europe));QVERIFY(repository.saveProfile(asia));
        Server france;france.profileId=europe.id;france.name=QStringLiteral("France 01");france.protocol=QStringLiteral("vless");france.address=QStringLiteral("fr.example.net");france.port=443;france.settingsJson=QStringLiteral(R"({"security":"tls"})");
        QVERIFY2(repository.saveServer(france),qPrintable(repository.lastError()));
        Server japan;japan.profileId=asia.id;japan.name=QStringLiteral("Japan 01");japan.protocol=QStringLiteral("trojan");japan.address=QStringLiteral("jp.example.net");japan.port=8443;
        QVERIFY(repository.saveServer(japan));QCOMPARE(repository.profiles().size(),2);QCOMPARE(repository.servers(europe.id).size(),1);QCOMPARE(repository.servers(asia.id).size(),1);
        QCOMPARE(repository.servers(europe.id).first().address,QStringLiteral("fr.example.net"));
    }
    void rejectsServerWithoutProfile() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("profiles.sqlite")));QVERIFY(repository.isOpen());
        Server item;item.name=QStringLiteral("Orphan");item.protocol=QStringLiteral("vless");item.address=QStringLiteral("example.net");item.port=443;
        QVERIFY(!repository.saveServer(item));
    }
    void deletingProfileCascadesItsServers() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("profiles.sqlite")));QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Temporary");QVERIFY(repository.saveProfile(profile));
        Server item;item.profileId=profile.id;item.name=QStringLiteral("Node");item.protocol=QStringLiteral("vmess");item.address=QStringLiteral("node.example.net");item.port=443;
        QVERIFY(repository.saveServer(item));QVERIFY(repository.removeProfile(profile.id));QVERIFY(repository.servers(profile.id).isEmpty());
    }
    void storesAndUpdatesSubscriptionsPerProfile() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("profiles.sqlite")));QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Subscriptions");QVERIFY(repository.saveProfile(profile));
        Subscription item;item.profileId=profile.id;item.name=QStringLiteral("Provider");item.url=QStringLiteral("https://sub.example.net/list");item.updateIntervalMinutes=120;
        QVERIFY2(repository.saveSubscription(item),qPrintable(repository.lastError()));
        QCOMPARE(repository.subscriptions(profile.id).size(),1);
        QVERIFY(repository.markSubscriptionUpdated(item.id,QStringLiteral("2026-11-29T12:00:00Z")));
        QCOMPARE(repository.subscriptions(profile.id).first().lastUpdatedUtc,QStringLiteral("2026-11-29T12:00:00Z"));
        QVERIFY(repository.removeSubscription(item.id));QVERIFY(repository.subscriptions(profile.id).isEmpty());
    }
    void rejectsUnsafeSubscriptionUrl() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("profiles.sqlite")));QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Test");QVERIFY(repository.saveProfile(profile));
        Subscription item;item.profileId=profile.id;item.name=QStringLiteral("Bad");item.url=QStringLiteral("file:///etc/passwd");
        QVERIFY(!repository.saveSubscription(item));
    }
};
QTEST_GUILESS_MAIN(ProfileRepositoryTests)
#include "test_profile_repository.moc"
