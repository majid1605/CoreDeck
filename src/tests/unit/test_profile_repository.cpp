#include "infrastructure/profile_repository.h"
#include "infrastructure/credential_key.h"
#include "application/instance_warp_policy.h"
#include "infrastructure/instance_repository.h"
#include "infrastructure/database_connection.h"
#include <QTemporaryDir>
#include <QDir>
#include <QStandardPaths>
#include <QFile>
#include <QFileDevice>
#include <QTest>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>
#include <QSet>
#include <QByteArray>
#include <algorithm>
using namespace coredeck;
namespace {
QByteArray repositoryTestKey()
{
    QByteArray key(32, '\0');
    for (int i = 0; i < key.size(); ++i)
        key[i] = static_cast<char>(0x31 + i);
    return key;
}
void installRepositoryTestKey(ProfileRepository& repository)
{
    repository.setCredentialKeyProviderForTesting([](QString*) { return repositoryTestKey(); });
}
}
class ProfileRepositoryTests final : public QObject {
    Q_OBJECT
private slots:
    void duplicatesProfileAtomicallyAndRemapsSubscriptionAndChainReferences(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("duplicate-profile.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile source;source.name=QStringLiteral("Source workspace");QVERIFY(repository.saveProfile(source));
        Subscription feed;feed.profileId=source.id;feed.name=QStringLiteral("Source feed");feed.url=QStringLiteral("https://feed.example.net/nodes");feed.updateIntervalMinutes=120;feed.lastUpdatedUtc=QStringLiteral("2026-12-01T10:00:00Z");QVERIFY(repository.saveSubscription(feed));
        Server first;first.profileId=source.id;first.subscriptionId=feed.id;first.name=QStringLiteral("First hop");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("first.example.net");first.port=443;first.settingsJson=QStringLiteral(R"({"user":"11111111-1111-4111-8111-111111111111"})");first.pinned=true;first.pinnedOrder=1;QVERIFY(repository.saveServer(first));
        Server second;second.profileId=source.id;second.name=QStringLiteral("Second hop");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("second.example.net");second.port=443;second.settingsJson=QStringLiteral(R"({"password":"secret"})");QVERIFY(repository.saveServer(second));
        Server routed;routed.profileId=source.id;routed.name=QStringLiteral("Dial-through server");routed.protocol=QStringLiteral("vmess");routed.address=QStringLiteral("routed.example.net");routed.port=443;
        routed.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("dialerServerIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(routed));
        Server offlineHop;offlineHop.profileId=source.id;offlineHop.name=QStringLiteral("Offline dependency");offlineHop.protocol=QStringLiteral("socks");offlineHop.address=QStringLiteral("offline.example.net");offlineHop.port=1080;offlineHop.enabled=false;offlineHop.sortOrder=5;QVERIFY(repository.saveServer(offlineHop));
        Server offlineRoute;offlineRoute.profileId=source.id;offlineRoute.name=QStringLiteral("Offline route");offlineRoute.protocol=QStringLiteral("vless");offlineRoute.address=QStringLiteral("offline-route.example.net");offlineRoute.port=443;offlineRoute.enabled=false;offlineRoute.sortOrder=4;
        offlineRoute.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("dialerServerIds"),QJsonArray{offlineHop.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(offlineRoute));
        Server chain;chain.profileId=source.id;chain.name=QStringLiteral("Two hop chain");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        QVERIFY2(repository.saveServer(chain),qPrintable(repository.lastError()));

        Profile duplicate;
        QVERIFY2(repository.duplicateProfile(source.id,QStringLiteral("Source workspace Copy"),&duplicate),qPrintable(repository.lastError()));
        QVERIFY(!duplicate.id.isNull());QVERIFY(duplicate.id!=source.id);
        const auto copiedSubscriptions=repository.subscriptions(duplicate.id);QCOMPARE(copiedSubscriptions.size(),1);
        QVERIFY(copiedSubscriptions.first().id!=feed.id);QCOMPARE(copiedSubscriptions.first().profileId,duplicate.id);
        QCOMPARE(copiedSubscriptions.first().lastUpdatedUtc,feed.lastUpdatedUtc);
        const auto copiedServers=repository.servers(duplicate.id);QCOMPARE(copiedServers.size(),6);
        QHash<QString,Server> byName;for(const auto& server:copiedServers)byName.insert(server.name,server);
        const Server copiedFirst=byName.value(QStringLiteral("First hop"));
        const Server copiedSecond=byName.value(QStringLiteral("Second hop"));
        const Server copiedRouted=byName.value(QStringLiteral("Dial-through server"));
        const Server copiedChain=byName.value(QStringLiteral("Two hop chain"));
        QVERIFY(!copiedFirst.id.isNull());QVERIFY(copiedFirst.id!=first.id);
        QCOMPARE(copiedFirst.subscriptionId,copiedSubscriptions.first().id);
        QVERIFY(copiedFirst.pinned);QCOMPARE(copiedFirst.pinnedOrder,1);
        QJsonParseError parseError;const auto chainDocument=QJsonDocument::fromJson(copiedChain.settingsJson.toUtf8(),&parseError);
        QCOMPARE(parseError.error,QJsonParseError::NoError);
        const auto mappedHops=chainDocument.object().value(QStringLiteral("serverIds")).toArray();
        QCOMPARE(mappedHops.size(),2);
        QCOMPARE(QUuid(mappedHops.at(0).toString()),copiedFirst.id);
        QCOMPARE(QUuid(mappedHops.at(1).toString()),copiedSecond.id);
        const auto copiedDialerIds=QJsonDocument::fromJson(copiedRouted.settingsJson.toUtf8()).object().value(QStringLiteral("dialerServerIds")).toArray();
        QCOMPARE(copiedDialerIds.size(),1);QCOMPARE(QUuid(copiedDialerIds.at(0).toString()),copiedFirst.id);

        Profile collision;
        QVERIFY(!repository.duplicateProfile(source.id,QStringLiteral("Source workspace Copy"),&collision));
        QCOMPARE(repository.profiles().size(),2);
        QCOMPARE(repository.servers(duplicate.id).size(),6);
        Server brokenChain;brokenChain.profileId=source.id;brokenChain.name=QStringLiteral("Broken chain");brokenChain.protocol=QStringLiteral("chain");brokenChain.address=QStringLiteral("chain");brokenChain.port=1;brokenChain.sortOrder=99;
        brokenChain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        QVERIFY(repository.saveServer(brokenChain));
        Profile failedCopy;
        QVERIFY(!repository.duplicateProfile(source.id,QStringLiteral("Broken Copy"),&failedCopy));
        QVERIFY(repository.lastError().contains(QStringLiteral("fewer than two")));
        QCOMPARE(repository.profiles().size(),2);
        QCOMPARE(repository.subscriptions(duplicate.id).size(),1);
        QCOMPARE(repository.servers(duplicate.id).size(),6);
    }

    void createsProfileAndInitialSubscriptionAtomically() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("atomic-profile-subscription.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));

        Profile profile;
        profile.name = QStringLiteral("Atomic workspace");
        Subscription subscription;
        subscription.profileId = profile.id;
        subscription.name = QStringLiteral("Initial feed");
        subscription.url = QStringLiteral("https://feed.example.net/nodes");
        subscription.updateIntervalMinutes = 720;
        QVERIFY2(repository.saveProfileAndSubscriptionAtomically(profile, subscription),
                 qPrintable(repository.lastError()));
        QCOMPARE(repository.profiles().size(), 1);
        QCOMPARE(repository.subscriptions(profile.id).size(), 1);

        Profile duplicate;
        duplicate.name = profile.name;
        Subscription duplicateSubscription;
        duplicateSubscription.profileId = duplicate.id;
        duplicateSubscription.name = QStringLiteral("Duplicate feed");
        duplicateSubscription.url = QStringLiteral("https://other.example.net/nodes");
        QVERIFY(!repository.saveProfileAndSubscriptionAtomically(duplicate, duplicateSubscription));
        QCOMPARE(repository.profiles().size(), 1);
        QCOMPARE(repository.subscriptions(profile.id).size(), 1);

        Profile invalid;
        invalid.name = QStringLiteral("Invalid feed workspace");
        Subscription invalidSubscription;
        invalidSubscription.profileId = invalid.id;
        invalidSubscription.name = QStringLiteral("Invalid feed");
        invalidSubscription.url = QStringLiteral("file:///etc/passwd");
        QVERIFY(!repository.saveProfileAndSubscriptionAtomically(invalid, invalidSubscription));
        QCOMPARE(repository.profiles().size(), 1);
        QCOMPARE(repository.subscriptions(invalid.id).size(), 0);
    }

    void credentialSettingsAreEncryptedAtRestAndOpenedByRepository()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("credential-roundtrip.sqlite"));
        const QString rawConnectionName = QStringLiteral("credential-raw-reader");
        QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), rawConnectionName);
        raw.setDatabaseName(path);
        QVERIFY(raw.open());

        ProfileRepository repository(path);
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Profile profile;
        profile.name = QStringLiteral("Credential round trip");
        QVERIFY(repository.saveProfile(profile));
        Server server;
        server.profileId = profile.id;
        server.name = QStringLiteral("Encrypted node");
        server.protocol = QStringLiteral("trojan");
        server.address = QStringLiteral("credentials.example.net");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"password":"plaintext-password-42"})");
        QVERIFY2(repository.saveServer(server), qPrintable(repository.lastError()));

        {
            QSqlQuery rawQuery(raw);
            rawQuery.prepare(QStringLiteral("SELECT settings_json FROM servers WHERE id=:id"));
            rawQuery.bindValue(QStringLiteral(":id"), server.id.toString(QUuid::WithoutBraces));
            QVERIFY(rawQuery.exec());
            QVERIFY(rawQuery.next());
            const QString stored = rawQuery.value(0).toString();
            QVERIFY(stored.startsWith(QStringLiteral("enc:v1:")));
            QVERIFY(!stored.contains(QStringLiteral("plaintext-password-42")));
        }

        const auto loaded = repository.servers(profile.id);
        QCOMPARE(loaded.size(), 1);
        QVERIFY(loaded.first().settingsJson.contains(QStringLiteral("plaintext-password-42")));
        raw.close();
        raw = QSqlDatabase();
        QSqlDatabase::removeDatabase(rawConnectionName);
    }

    void credentialDecryptionFailureIsReportedAndFailsClosed()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("credential-corrupt.sqlite"));
        const QString rawConnectionName = QStringLiteral("credential-raw-writer");
        QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), rawConnectionName);
        raw.setDatabaseName(path);
        QVERIFY(raw.open());

        ProfileRepository repository(path);
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Profile profile;
        profile.name = QStringLiteral("Corrupt credential");
        QVERIFY(repository.saveProfile(profile));
        Server server;
        server.profileId = profile.id;
        server.name = QStringLiteral("Broken credential server");
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("broken.example.net");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"id":"private-id"})");
        QVERIFY(repository.saveServer(server));

        {
            QSqlQuery corrupt(raw);
            corrupt.prepare(QStringLiteral("UPDATE servers SET settings_json=:value WHERE id=:id"));
            corrupt.bindValue(QStringLiteral(":value"), QStringLiteral("enc:v1:AAAA:BBBB"));
            corrupt.bindValue(QStringLiteral(":id"), server.id.toString(QUuid::WithoutBraces));
            QVERIFY(corrupt.exec());
        }
        raw.close();
        raw = QSqlDatabase();
        QSqlDatabase::removeDatabase(rawConnectionName);

        const auto loaded = repository.servers(profile.id);
        QCOMPARE(loaded.size(), 1);
        QVERIFY(loaded.first().settingsJson.isEmpty());
        QVERIFY(!loaded.first().credentialsReadable);
        QVERIFY(repository.lastError().contains(QStringLiteral("Broken credential server")));
        Server attemptedOverwrite = loaded.first();
        attemptedOverwrite.name = QStringLiteral("Do not erase credentials");
        QVERIFY(!repository.saveServer(attemptedOverwrite));
        QVERIFY(repository.lastError().contains(QStringLiteral("could not be decrypted")));

        const auto allLoaded = repository.allServers();
        QCOMPARE(allLoaded.size(), 1);
        QVERIFY(allLoaded.first().settingsJson.isEmpty());
        QVERIFY(repository.lastError().contains(QStringLiteral("Broken credential server")));
        QVERIFY(repository.lastError().contains(QStringLiteral("Could not decrypt")));
    }

    void encryptedManagedWarpMarkerSurvivesRepositoryRoundTrip()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("encrypted-warp.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));

        Profile profile;
        profile.name = QStringLiteral("WARP profile");
        QVERIFY(repository.saveProfile(profile));
        Server warp;
        warp.profileId = profile.id;
        warp.name = QStringLiteral("Managed Cloudflare WARP");
        warp.protocol = QStringLiteral("masque");
        warp.address = QStringLiteral("engage.cloudflareclient.com");
        warp.port = 2408;
        warp.settingsJson = QStringLiteral(R"({"warpManaged":true})");
        QVERIFY2(repository.saveServer(warp), qPrintable(repository.lastError()));

        const auto loaded = repository.servers(profile.id);
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded.first().settingsJson, QStringLiteral(R"({"warpManaged":true})"));
        QVERIFY(instance_warp::isManagedWarpServer(loaded.first()));
    }

    void subscriptionRefreshPreservesEncryptedServerIdsAndPinnedState()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("encrypted-subscription.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Profile profile;
        profile.name = QStringLiteral("Subscription identity");
        QVERIFY(repository.saveProfile(profile));
        Subscription subscription;
        subscription.profileId = profile.id;
        subscription.name = QStringLiteral("Encrypted feed");
        subscription.url = QStringLiteral("https://feed.example.net/nodes");
        QVERIFY(repository.saveSubscription(subscription));

        Server first;
        first.profileId = profile.id;
        first.subscriptionId = subscription.id;
        first.name = QStringLiteral("Pinned feed server");
        first.protocol = QStringLiteral("vless");
        first.address = QStringLiteral("first.example.net");
        first.port = 443;
        first.settingsJson = QStringLiteral(R"({"id":"same-secret"})");
        first.pinned = true;
        first.pinnedOrder = 3;
        QVERIFY(repository.saveServer(first));
        QVERIFY2(repository.saveServerTestResult(first.id, QStringLiteral("tcp"), true,
                                                 QStringLiteral("pre-refresh history"), 12.5),
                 qPrintable(repository.lastError()));

        Server second = first;
        second.id = QUuid::createUuid();
        second.name = QStringLiteral("Second feed server");
        second.address = QStringLiteral("second.example.net");
        second.pinned = false;
        second.pinnedOrder = 0;
        QVERIFY(repository.saveServer(second));

        const QList<Server> incoming{first, second};
        QVERIFY2(repository.replaceSubscriptionServers(subscription.id, profile.id, incoming),
                 qPrintable(repository.lastError()));
        const auto refreshed = repository.servers(profile.id);
        QCOMPARE(refreshed.size(), 2);
        QHash<QString, Server> byAddress;
        for (const Server& server : refreshed) byAddress.insert(server.address, server);
        QCOMPARE(byAddress.value(first.address).id, first.id);
        const auto firstHistory = repository.serverTestHistory(first.id);
        QCOMPARE(firstHistory.size(), 1);
        QCOMPARE(firstHistory.first().result, QStringLiteral("pre-refresh history"));
        QCOMPARE(byAddress.value(first.address).tcpTestResult, QStringLiteral("pre-refresh history"));
        QVERIFY(byAddress.value(first.address).pinned);
        QCOMPARE(byAddress.value(first.address).pinnedOrder, 3);
        QCOMPARE(byAddress.value(second.address).id, second.id);
        QVERIFY(!byAddress.value(second.address).pinned);
    }

    void subscriptionRefreshRejectsDuplicateIncomingServerIds()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("duplicate-incoming-ids.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Profile profile;
        profile.name = QStringLiteral("Duplicate incoming IDs");
        QVERIFY(repository.saveProfile(profile));
        Subscription subscription;
        subscription.profileId = profile.id;
        subscription.name = QStringLiteral("Feed");
        subscription.url = QStringLiteral("https://feed.example.net/duplicate-ids");
        QVERIFY(repository.saveSubscription(subscription));

        Server first;
        first.id = QUuid::createUuid();
        first.name = QStringLiteral("First");
        first.protocol = QStringLiteral("vless");
        first.address = QStringLiteral("first.example.net");
        first.port = 443;
        Server second = first;
        second.name = QStringLiteral("Second");
        second.address = QStringLiteral("second.example.net");

        QVERIFY(!repository.replaceSubscriptionServers(subscription.id, profile.id, {first, second}));
        QVERIFY(repository.lastError().contains(QStringLiteral("multiple incoming servers share the same ID")));
        QCOMPARE(repository.servers(profile.id).size(), 0);
    }

    void subscriptionRefreshPreservesDuplicateIdentityRows()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("duplicate-subscription-identities.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));

        Profile profile;
        profile.name = QStringLiteral("Duplicate subscription identities");
        QVERIFY(repository.saveProfile(profile));
        Subscription subscription;
        subscription.profileId = profile.id;
        subscription.name = QStringLiteral("Duplicate feed");
        subscription.url = QStringLiteral("https://feed.example.net/duplicates");
        QVERIFY(repository.saveSubscription(subscription));

        Server first;
        first.profileId = profile.id;
        first.subscriptionId = subscription.id;
        first.name = QStringLiteral("Duplicate A");
        first.protocol = QStringLiteral("vless");
        first.address = QStringLiteral("same.example.net");
        first.port = 443;
        first.settingsJson = QStringLiteral(R"({"id":"same-secret"})");
        first.pinned = true;
        first.pinnedOrder = 4;
        QVERIFY2(repository.saveServer(first), qPrintable(repository.lastError()));

        Server second = first;
        second.id = QUuid::createUuid();
        second.name = QStringLiteral("Duplicate B");
        second.pinned = false;
        second.pinnedOrder = 0;
        QVERIFY2(repository.saveServer(second), qPrintable(repository.lastError()));

        Server incomingFirst = first;
        incomingFirst.id = QUuid::createUuid();
        incomingFirst.name = QStringLiteral("Refreshed duplicate A");
        Server incomingSecond = second;
        incomingSecond.id = QUuid::createUuid();
        incomingSecond.name = QStringLiteral("Refreshed duplicate B");

        QVERIFY2(repository.replaceSubscriptionServers(
                     subscription.id, profile.id, {incomingFirst, incomingSecond}),
                 qPrintable(repository.lastError()));

        const auto refreshed = repository.servers(profile.id);
        QCOMPARE(refreshed.size(), 2);
        QSet<QUuid> refreshedIds;
        QSet<QUuid> pinnedIds;
        for (const Server& server : refreshed) {
            refreshedIds.insert(server.id);
            if (server.pinned) {
                pinnedIds.insert(server.id);
                QCOMPARE(server.pinnedOrder, 4);
            }
        }
        QCOMPARE(refreshedIds, QSet<QUuid>({first.id, second.id}));
        QCOMPARE(pinnedIds, QSet<QUuid>({first.id}));
    }

    void linuxEnsureDoesNotReplaceAnInaccessibleExistingKey()
    {
#ifdef Q_OS_LINUX
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString binDirectory = directory.filePath(QStringLiteral("bin"));
        QVERIFY(QDir().mkpath(binDirectory));
        const QString executable = QDir(binDirectory).filePath(QStringLiteral("secret-tool"));
        const QString marker = directory.filePath(QStringLiteral("store-was-called"));
        QFile script(executable);
        QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray scriptContents = QByteArrayLiteral(
            "#!/bin/sh\n"
            "case \"$1\" in\n"
            "  search) printf '[existing-item]\\nlabel = CoreDeck credentials key\\n'; exit 0 ;;\n"
            "  lookup) exit 1 ;;\n"
            "  store) printf 'called\\n' > \"$COREDECK_TEST_STORE_MARKER\"; exit 0 ;;\n"
            "esac\n"
            "exit 2\n");
        QCOMPARE(script.write(scriptContents), qint64(scriptContents.size()));
        script.close();
        QVERIFY(QFile::setPermissions(executable,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

        const QByteArray oldPath = qgetenv("PATH");
        const QByteArray oldMarker = qgetenv("COREDECK_TEST_STORE_MARKER");
        qputenv("PATH", (binDirectory.toLocal8Bit() + QByteArrayLiteral(":") + oldPath));
        qputenv("COREDECK_TEST_STORE_MARKER", marker.toLocal8Bit());
        const bool fakeToolFound = QStandardPaths::findExecutable(QStringLiteral("secret-tool")) == executable;

        QString error;
        QStandardPaths::setTestModeEnabled(true);
        const QByteArray key = ensureCredentialKey(&error);
        QStandardPaths::setTestModeEnabled(false);

        if (oldPath.isNull()) qunsetenv("PATH"); else qputenv("PATH", oldPath);
        if (oldMarker.isNull()) qunsetenv("COREDECK_TEST_STORE_MARKER");
        else qputenv("COREDECK_TEST_STORE_MARKER", oldMarker);

        QVERIFY(fakeToolFound);
        QVERIFY2(key.isEmpty(), qPrintable(error));
        QVERIFY(!error.isEmpty());
        QVERIFY2(!QFile::exists(marker),
                 "An inaccessible existing key must never trigger secret-tool store.");
#else
        QSKIP("Linux Secret Service behavior is only applicable on Linux.");
#endif
    }

    void linuxEnsureCreatesKeyWhenSecretServiceConfirmsNoItem()
    {
#ifdef Q_OS_LINUX
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString binDirectory = directory.filePath(QStringLiteral("bin"));
        QVERIFY(QDir().mkpath(binDirectory));
        const QString executable = QDir(binDirectory).filePath(QStringLiteral("secret-tool"));
        const QString marker = directory.filePath(QStringLiteral("item-exists"));
        const QString secretFile = directory.filePath(QStringLiteral("stored-secret"));
        QFile script(executable);
        QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray scriptContents = QByteArrayLiteral(
            "#!/bin/sh\n"
            "case \"$1\" in\n"
            "  search) if [ -f \"$COREDECK_TEST_ITEM_MARKER\" ]; then printf '[created-item]\\nlabel = CoreDeck credentials key\\n'; fi; exit 0 ;;\n"
            "  lookup) if [ -f \"$COREDECK_TEST_ITEM_MARKER\" ]; then cat \"$COREDECK_TEST_SECRET_FILE\"; exit 0; else exit 1; fi ;;\n"
            "  store) cat > \"$COREDECK_TEST_SECRET_FILE\"; : > \"$COREDECK_TEST_ITEM_MARKER\"; exit 0 ;;\n"
            "esac\n"
            "exit 2\n");
        QCOMPARE(script.write(scriptContents), qint64(scriptContents.size()));
        script.close();
        QVERIFY(QFile::setPermissions(executable,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

        const QByteArray oldPath = qgetenv("PATH");
        const QByteArray oldMarker = qgetenv("COREDECK_TEST_ITEM_MARKER");
        const QByteArray oldSecret = qgetenv("COREDECK_TEST_SECRET_FILE");
        qputenv("PATH", binDirectory.toLocal8Bit() + QByteArrayLiteral(":") + oldPath);
        qputenv("COREDECK_TEST_ITEM_MARKER", marker.toLocal8Bit());
        qputenv("COREDECK_TEST_SECRET_FILE", secretFile.toLocal8Bit());
        const bool fakeToolFound = QStandardPaths::findExecutable(QStringLiteral("secret-tool")) == executable;

        QString error;
        QStandardPaths::setTestModeEnabled(true);
        const QByteArray key = ensureCredentialKey(&error);
        QStandardPaths::setTestModeEnabled(false);

        if (oldPath.isNull()) qunsetenv("PATH"); else qputenv("PATH", oldPath);
        if (oldMarker.isNull()) qunsetenv("COREDECK_TEST_ITEM_MARKER");
        else qputenv("COREDECK_TEST_ITEM_MARKER", oldMarker);
        if (oldSecret.isNull()) qunsetenv("COREDECK_TEST_SECRET_FILE");
        else qputenv("COREDECK_TEST_SECRET_FILE", oldSecret);

        QVERIFY(fakeToolFound);
        QVERIFY2(key.size() == 32, qPrintable(error));
        QVERIFY2(QFile::exists(marker) && QFile::exists(secretFile),
                 "A confirmed-missing key must be created and then read back.");
#else
        QSKIP("Linux Secret Service behavior is only applicable on Linux.");
#endif
    }

    void normalRepositoryConstructionDoesNotLoadCredentialKey()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("lazy-key.sqlite")));
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        QCOMPARE(repository.profiles().size(), 0);
        QVERIFY(repository.lastError().isEmpty());
    }

    void linuxRepositoryConstructionDoesNotInvokeSecretTool()
    {
#ifdef Q_OS_LINUX
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString binDirectory = directory.filePath(QStringLiteral("bin"));
        QVERIFY(QDir().mkpath(binDirectory));
        const QString executable = QDir(binDirectory).filePath(QStringLiteral("secret-tool"));
        const QString marker = directory.filePath(QStringLiteral("secret-tool-was-invoked"));
        QFile script(executable);
        QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray scriptContents = QByteArrayLiteral(
            "#!/bin/sh\n"
            "printf 'called\\n' >> \"$COREDECK_TEST_SECRET_TOOL_MARKER\"\n"
            "exit 1\n");
        QCOMPARE(script.write(scriptContents), qint64(scriptContents.size()));
        script.close();
        QVERIFY(QFile::setPermissions(executable,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

        const QByteArray oldPath = qgetenv("PATH");
        const QByteArray oldMarker = qgetenv("COREDECK_TEST_SECRET_TOOL_MARKER");
        qputenv("PATH", binDirectory.toLocal8Bit() + QByteArrayLiteral(":") + oldPath);
        qputenv("COREDECK_TEST_SECRET_TOOL_MARKER", marker.toLocal8Bit());
        const bool fakeToolFound = QStandardPaths::findExecutable(QStringLiteral("secret-tool")) == executable;

        bool repositoryOpened = false;
        int profileCount = -1;
        QString repositoryError;
        {
            ProfileRepository repository(directory.filePath(QStringLiteral("lazy-key-no-process.sqlite")));
            repositoryOpened = repository.isOpen();
            repositoryError = repository.lastError();
            profileCount = repository.profiles().size();
        }

        if (oldPath.isNull()) qunsetenv("PATH"); else qputenv("PATH", oldPath);
        if (oldMarker.isNull()) qunsetenv("COREDECK_TEST_SECRET_TOOL_MARKER");
        else qputenv("COREDECK_TEST_SECRET_TOOL_MARKER", oldMarker);

        QVERIFY(fakeToolFound);
        QVERIFY2(repositoryOpened, qPrintable(repositoryError));
        QCOMPARE(profileCount, 0);
        QVERIFY2(!QFile::exists(marker),
                 "Constructing a normal repository must not query the OS secret store.");
#else
        QSKIP("Linux Secret Service behavior is only applicable on Linux.");
#endif
    }

    void recordsProfileSchemaMigrationVersion(){QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("schema.sqlite")));
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));QCOMPARE(repository.schemaVersion(),7);}
    void databaseFileIsRestrictedToOwnerOnUnix() {
#ifndef Q_OS_WIN
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("private-profile.sqlite"));
        ProfileRepository repository(path);
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        const QFileDevice::Permissions permissions = QFile::permissions(path);
        QVERIFY(permissions.testFlag(QFileDevice::ReadOwner));
        QVERIFY(permissions.testFlag(QFileDevice::WriteOwner));
        QVERIFY(!permissions.testFlag(QFileDevice::ReadGroup));
        QVERIFY(!permissions.testFlag(QFileDevice::WriteGroup));
        QVERIFY(!permissions.testFlag(QFileDevice::ReadOther));
        QVERIFY(!permissions.testFlag(QFileDevice::WriteOther));
#else
        QSKIP("Unix owner-only file mode assertion is not applicable on Windows.");
#endif
    }

    void serverSummaryKeepsPerModeTestTimestampAndStatusTogether() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("test-results.sqlite"));
        ProfileRepository repository(databasePath);
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Profile profile; profile.name = QStringLiteral("Connection tests");
        QVERIFY(repository.saveProfile(profile));
        Server server; server.profileId = profile.id; server.name = QStringLiteral("Test endpoint");
        server.protocol = QStringLiteral("vless"); server.address = QStringLiteral("edge.example.net"); server.port = 443;
        QVERIFY(repository.saveServer(server));

        const QString connectionName = QStringLiteral("test-results-writer");
        QSqlDatabase writer = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        writer.setDatabaseName(databasePath);
        QVERIFY(writer.open());
        {
        QSqlQuery insert(writer);
        insert.prepare(QStringLiteral("INSERT INTO server_test_results(server_id,mode,status,result,metric,tested_at_utc) VALUES(:id,:mode,:status,:result,:metric,:tested)"));
        const auto add = [&](const QString& mode, const QString& status, const QString& result,
                             double metric, const QString& testedAt) {
            insert.bindValue(QStringLiteral(":id"), server.id.toString(QUuid::WithoutBraces));
            insert.bindValue(QStringLiteral(":mode"), mode);
            insert.bindValue(QStringLiteral(":status"), status);
            insert.bindValue(QStringLiteral(":result"), result);
            insert.bindValue(QStringLiteral(":metric"), metric);
            insert.bindValue(QStringLiteral(":tested"), testedAt);
            return insert.exec();
        };
        QVERIFY(add(QStringLiteral("tcp"), QStringLiteral("success"), QStringLiteral("TCP 18 ms"),
                    18.0, QStringLiteral("2026-12-19T14:59:00.000Z")));
        QVERIFY(add(QStringLiteral("real"), QStringLiteral("success"), QStringLiteral("Tunnel 42 ms"),
                    42.0, QStringLiteral("2026-12-19T14:58:00.000Z")));
        QVERIFY(add(QStringLiteral("speed"), QStringLiteral("success"), QStringLiteral("Download 32 Mbps"),
                    32.0, QStringLiteral("2026-12-19T14:57:00.000Z")));
        }
        writer.close();
        writer = QSqlDatabase();
        QSqlDatabase::removeDatabase(connectionName);

        const QList<Server> servers = repository.servers(profile.id);
        QCOMPARE(servers.size(), 1);
        const Server summary = servers.first();
        QCOMPARE(summary.tcpTestStatus, QStringLiteral("success"));
        QCOMPARE(summary.realTestStatus, QStringLiteral("success"));
        QCOMPARE(summary.speedTestStatus, QStringLiteral("success"));
        QCOMPARE(summary.realLatencyMs, qint64(42));
        QCOMPARE(summary.downloadSpeedMbps, 32.0);
        QCOMPARE(summary.tcpTestedAtUtc, QStringLiteral("2026-12-19T14:59:00.000Z"));
        QCOMPARE(summary.realTestedAtUtc, QStringLiteral("2026-12-19T14:58:00.000Z"));
        QCOMPARE(summary.speedTestedAtUtc, QStringLiteral("2026-12-19T14:57:00.000Z"));
    }

    void persistsProfileDnsAndRoutingJson(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("profile-dns-routing.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile profile;profile.name=QStringLiteral("Test DNS Routing");
        profile.dnsJson=QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"],"tag":"dns"})");
        profile.routingRulesJson=QStringLiteral(R"([{"type":"field","outboundTag":"proxy","domain":["geosite:category-ads-all"]}])");
        QVERIFY(repository.saveProfile(profile));
        const auto profiles=repository.profiles();
        QCOMPARE(profiles.size(),1);
        QCOMPARE(profiles.first().dnsJson,profile.dnsJson);
        QCOMPARE(profiles.first().routingRulesJson,profile.routingRulesJson);
        // Test default values when empty
        Profile profile2;profile2.name=QStringLiteral("Test Defaults");
        QVERIFY(repository.saveProfile(profile2));
        const auto allProfiles=repository.profiles();
        QCOMPARE(allProfiles.size(),2);
        for(const auto& p: allProfiles){
            if(p.id==profile2.id){
                QVERIFY(!p.dnsJson.isEmpty());
                QVERIFY(!p.routingRulesJson.isEmpty());
            }
        }
    }
    void boundsServerTestHistoryAndDeletesItWithServer() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        Profile profile; profile.name = QStringLiteral("History retention");
        ProfileRepository repository(directory.filePath(QStringLiteral("history-retention.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        QVERIFY(repository.saveProfile(profile));
        Server server; server.profileId = profile.id; server.name = QStringLiteral("History node");
        server.protocol = QStringLiteral("socks"); server.address = QStringLiteral("127.0.0.1"); server.port = 1080;
        QVERIFY(repository.saveServer(server));
        for (int i = 0; i < 505; ++i)
            QVERIFY2(repository.saveServerTestResult(server.id, QStringLiteral("tcp"), true,
                QStringLiteral("probe-%1").arg(i), i), qPrintable(repository.lastError()));
        const auto latest = repository.serverTestHistory(server.id, 500);
        QCOMPARE(latest.size(), 500);
        QCOMPARE(latest.first().result, QStringLiteral("probe-504"));
        QCOMPARE(latest.last().result, QStringLiteral("probe-5"));
        QVERIFY(repository.removeServer(server.id));
        QVERIFY(repository.serverTestHistory(server.id).isEmpty());
    }

    void persistsIndependentServerTestResults(){
        QTemporaryDir d;const QString path=d.filePath(QStringLiteral("tests.sqlite"));Profile profile;profile.name=QStringLiteral("Test results");QUuid serverId;
        {ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));QVERIFY(repository.saveProfile(profile));Server server;server.profileId=profile.id;server.name=QStringLiteral("Persisted test node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("test.example.net");server.port=443;serverId=server.id;QVERIFY(repository.saveServer(server));QVERIFY(repository.saveServerTestResult(serverId,QStringLiteral("tcp"),true,QStringLiteral("42 ms"),42));QVERIFY(repository.saveServerTestResult(serverId,QStringLiteral("real"),false,QStringLiteral("HTTP 502"),-1));QVERIFY(repository.saveServerTestResult(serverId,QStringLiteral("speed"),true,QStringLiteral("18.5 Mbit/s"),18.5));QVERIFY(repository.saveServerTestResult(serverId,QStringLiteral("tcp"),true,QStringLiteral("38 ms"),38));}
        {ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));const auto servers=repository.servers(profile.id);QCOMPARE(servers.size(),1);QCOMPARE(servers.first().tcpTestResult,QStringLiteral("38 ms"));QCOMPARE(servers.first().tcpLatencyMs,38);QCOMPARE(servers.first().realTestResult,QStringLiteral("HTTP 502"));QCOMPARE(servers.first().downloadSpeedMbps,18.5);QVERIFY(!servers.first().lastTestedAtUtc.isEmpty());const auto history=repository.serverTestHistory(serverId);QCOMPARE(history.size(),4);QCOMPARE(history.at(0).mode,QStringLiteral("tcp"));QCOMPARE(history.at(0).result,QStringLiteral("38 ms"));QCOMPARE(history.at(1).mode,QStringLiteral("speed"));QCOMPARE(history.at(2).mode,QStringLiteral("real"));QCOMPARE(history.at(3).mode,QStringLiteral("tcp"));const auto loadedServer=repository.servers(profile.id).first();QCOMPARE(loadedServer.tcpTestStatus,QStringLiteral("success"));QCOMPARE(loadedServer.realTestStatus,QStringLiteral("failed"));QCOMPARE(loadedServer.speedTestStatus,QStringLiteral("success"));}
    }
    void upgradesLegacyServerSubscriptionColumn(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("legacy-profile.sqlite"));
        const QString connection=QUuid::createUuid().toString(QUuid::WithoutBraces);const QString profileId=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);db.setDatabaseName(path);QVERIFY(db.open());QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE profiles(id TEXT PRIMARY KEY NOT NULL,name TEXT NOT NULL COLLATE NOCASE UNIQUE,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE servers(id TEXT PRIMARY KEY NOT NULL,profile_id TEXT NOT NULL,name TEXT NOT NULL,protocol TEXT NOT NULL,address TEXT NOT NULL,port INTEGER NOT NULL,settings_json TEXT NOT NULL DEFAULT '{}',enabled INTEGER NOT NULL DEFAULT 1,sort_order INTEGER NOT NULL DEFAULT 0,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,FOREIGN KEY(profile_id) REFERENCES profiles(id) ON DELETE CASCADE)")));
            q.prepare(QStringLiteral("INSERT INTO profiles(id,name) VALUES(:id,'Legacy profile')"));q.bindValue(QStringLiteral(":id"),profileId);QVERIFY(q.exec());
            q.prepare(QStringLiteral("INSERT INTO servers(id,profile_id,name,protocol,address,port) VALUES(:id,:profile,'Legacy node','vless','legacy.example.net',443)"));
            q.bindValue(QStringLiteral(":id"),QUuid::createUuid().toString(QUuid::WithoutBraces));q.bindValue(QStringLiteral(":profile"),profileId);QVERIFY(q.exec());db.close();
        }
        QSqlDatabase::removeDatabase(connection);
        ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));QCOMPARE(repository.schemaVersion(),7);
        const auto servers=repository.servers(QUuid(profileId));QCOMPARE(servers.size(),1);QCOMPARE(servers.first().name,QStringLiteral("Legacy node"));QVERIFY(servers.first().subscriptionId.isNull());
    }
    void restoresProfilesServersAndSubscriptionsAfterRestart(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("restart.sqlite"));
        QUuid profileId,serverId,subscriptionId;
        {
            ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            Profile profile;profile.name=QStringLiteral("Persisted workspace");profileId=profile.id;QVERIFY(repository.saveProfile(profile));
            Server server;server.profileId=profileId;server.name=QStringLiteral("Persisted node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("persist.example.net");server.port=443;serverId=server.id;QVERIFY(repository.saveServer(server));
            Subscription subscription;subscription.profileId=profileId;subscription.name=QStringLiteral("Persisted feed");subscription.url=QStringLiteral("https://feed.example.net/list");subscription.updateIntervalMinutes=90;subscriptionId=subscription.id;QVERIFY(repository.saveSubscription(subscription));
            QVERIFY(repository.markSubscriptionUpdated(subscriptionId,QStringLiteral("2026-12-01T10:00:00Z")));
        }
        {
            ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            const auto profiles=repository.profiles();QCOMPARE(profiles.size(),1);QCOMPARE(profiles.first().id,profileId);
            const auto servers=repository.servers(profileId);QCOMPARE(servers.size(),1);QCOMPARE(servers.first().id,serverId);QCOMPARE(servers.first().name,QStringLiteral("Persisted node"));
            const auto subscriptions=repository.subscriptions(profileId);QCOMPARE(subscriptions.size(),1);QCOMPARE(subscriptions.first().id,subscriptionId);
            QCOMPARE(subscriptions.first().updateIntervalMinutes,90);QCOMPARE(subscriptions.first().lastUpdatedUtc,QStringLiteral("2026-12-01T10:00:00Z"));
        }
    }
    void storesIndependentProfilesAndServers(){QTemporaryDir d;ProfileRepository r(d.filePath(QStringLiteral("profiles.sqlite")));
        installRepositoryTestKey(r);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));Profile eu;eu.name=QStringLiteral("Europe");Profile as;as.name=QStringLiteral("Asia");QVERIFY(r.saveProfile(eu));QVERIFY(r.saveProfile(as));Server a;a.profileId=eu.id;a.name=QStringLiteral("France 01");a.protocol=QStringLiteral("vless");a.address=QStringLiteral("fr.example.net");a.port=443;a.settingsJson=QStringLiteral(R"({"security":"tls"})");QVERIFY2(r.saveServer(a),qPrintable(r.lastError()));Server b;b.profileId=as.id;b.name=QStringLiteral("Japan 01");b.protocol=QStringLiteral("trojan");b.address=QStringLiteral("jp.example.net");b.port=8443;QVERIFY(r.saveServer(b));QCOMPARE(r.profiles().size(),2);QCOMPARE(r.servers(eu.id).size(),1);QCOMPARE(r.servers(as.id).size(),1);}
    void isolatesServersAndSubscriptionsAcrossProfileWorkspaces(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("profile-isolation.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile europe;europe.name=QStringLiteral("Europe");QVERIFY(repository.saveProfile(europe));
        Profile asia;asia.name=QStringLiteral("Asia");QVERIFY(repository.saveProfile(asia));
        Subscription europeFeed;europeFeed.profileId=europe.id;europeFeed.name=QStringLiteral("Europe feed");europeFeed.url=QStringLiteral("https://eu.example.net/feed");
        Subscription asiaFeed;asiaFeed.profileId=asia.id;asiaFeed.name=QStringLiteral("Asia feed");asiaFeed.url=QStringLiteral("https://asia.example.net/feed");
        QVERIFY2(repository.saveSubscription(europeFeed),qPrintable(repository.lastError()));
        QVERIFY2(repository.saveSubscription(asiaFeed),qPrintable(repository.lastError()));
        Server europeNode;europeNode.profileId=europe.id;europeNode.name=QStringLiteral("Paris");europeNode.protocol=QStringLiteral("vless");europeNode.address=QStringLiteral("paris.example.net");europeNode.port=443;
        Server asiaNode;asiaNode.profileId=asia.id;asiaNode.name=QStringLiteral("Tokyo");asiaNode.protocol=QStringLiteral("trojan");asiaNode.address=QStringLiteral("tokyo.example.net");asiaNode.port=8443;
        QVERIFY2(repository.saveServer(europeNode),qPrintable(repository.lastError()));
        QVERIFY2(repository.saveServer(asiaNode),qPrintable(repository.lastError()));
        const auto europeServers=repository.servers(europe.id);
        const auto asiaServers=repository.servers(asia.id);
        const auto europeSubscriptions=repository.subscriptions(europe.id);
        const auto asiaSubscriptions=repository.subscriptions(asia.id);
        QCOMPARE(europeServers.size(),1);QCOMPARE(europeServers.first().id,europeNode.id);
        QCOMPARE(asiaServers.size(),1);QCOMPARE(asiaServers.first().id,asiaNode.id);
        QCOMPARE(europeSubscriptions.size(),1);QCOMPARE(europeSubscriptions.first().id,europeFeed.id);
        QCOMPARE(asiaSubscriptions.size(),1);QCOMPARE(asiaSubscriptions.first().id,asiaFeed.id);
        QVERIFY(repository.setServerPinned(europeNode.id,true));
        QVERIFY(!repository.servers(asia.id).first().pinned);
    }

    void preventsDisablingServersUsedByInstancesOrChains(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        DatabaseConnection connection(directory.filePath(QStringLiteral("disable-guards.sqlite")));QVERIFY2(connection.isOpen(),qPrintable(connection.lastError()));
        InstanceRepository instances(connection.database());QVERIFY2(instances.isOpen(),qPrintable(instances.lastError()));
        ProfileRepository profiles(connection.database());
        installRepositoryTestKey(profiles);QVERIFY2(profiles.isOpen(),qPrintable(profiles.lastError()));
        Profile profile;profile.name=QStringLiteral("Disable guard");QVERIFY(profiles.saveProfile(profile));
        Server node;node.profileId=profile.id;node.name=QStringLiteral("Referenced node");node.protocol=QStringLiteral("vless");node.address=QStringLiteral("node.example.net");node.port=443;QVERIFY(profiles.saveServer(node));
        Instance instance;instance.name=QStringLiteral("Assigned instance");instance.profileId=profile.id;instance.serverId=node.id;QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        Server disabled=node;disabled.enabled=false;QVERIFY(!profiles.saveServer(disabled));QVERIFY(profiles.lastError().contains(QStringLiteral("assigned to Instance")));
        instance.serverId={};QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        Server chain;chain.profileId=profile.id;chain.name=QStringLiteral("Node route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{node.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        QVERIFY(profiles.saveServer(chain));QVERIFY(!profiles.saveServer(disabled));QVERIFY(profiles.lastError().contains(QStringLiteral("Proxy Chain")));
        QVERIFY(profiles.removeServer(chain.id));QVERIFY(profiles.saveServer(disabled));
        const auto stored=profiles.servers(profile.id);const auto found=std::find_if(stored.cbegin(),stored.cend(),[&](const Server& server){return server.id==node.id;});
        QVERIFY(found!=stored.cend());QVERIFY(!found->enabled);
    }
    void preventsDeletingProfileOrServersWithLiveReferences(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        DatabaseConnection connection(directory.filePath(QStringLiteral("delete-guards.sqlite")));QVERIFY2(connection.isOpen(),qPrintable(connection.lastError()));
        InstanceRepository instances(connection.database());QVERIFY2(instances.isOpen(),qPrintable(instances.lastError()));
        ProfileRepository profiles(connection.database());
        installRepositoryTestKey(profiles);QVERIFY2(profiles.isOpen(),qPrintable(profiles.lastError()));
        Profile profile;profile.name=QStringLiteral("Protected Profile");QVERIFY(profiles.saveProfile(profile));
        Server hop;hop.profileId=profile.id;hop.name=QStringLiteral("Protected hop");hop.protocol=QStringLiteral("vless");hop.address=QStringLiteral("hop.example.net");hop.port=443;QVERIFY(profiles.saveServer(hop));
        Server chain;chain.profileId=profile.id;chain.name=QStringLiteral("Protected chain");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{hop.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        QVERIFY(profiles.saveServer(chain));
        Instance instance;instance.name=QStringLiteral("Profile owner");instance.profileId=profile.id;instance.serverId=chain.id;
        QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        QVERIFY(!profiles.removeProfile(profile.id));QVERIFY(profiles.lastError().contains(QStringLiteral("assigned to Instance")));
        QVERIFY(!profiles.removeServer(chain.id));QVERIFY(profiles.lastError().contains(QStringLiteral("assigned to Instance")));
        instance.serverId={};QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        QVERIFY(!profiles.removeServer(hop.id));QVERIFY(profiles.lastError().contains(QStringLiteral("Proxy Chain")));
        QVERIFY(profiles.removeServer(chain.id));QVERIFY(profiles.removeServer(hop.id));
        QVERIFY(instances.remove(instance.id));QVERIFY(profiles.removeProfile(profile.id));
    }
    void rejectsServerWithoutProfile(){QTemporaryDir d;ProfileRepository r(d.filePath(QStringLiteral("profiles.sqlite")));
        installRepositoryTestKey(r);QVERIFY(r.isOpen());Server s;s.name=QStringLiteral("Orphan");s.protocol=QStringLiteral("vless");s.address=QStringLiteral("example.net");s.port=443;QVERIFY(!r.saveServer(s));}
    void deletingProfileCascadesItsServers(){QTemporaryDir d;ProfileRepository r(d.filePath(QStringLiteral("profiles.sqlite")));
        installRepositoryTestKey(r);QVERIFY(r.isOpen());Profile p;p.name=QStringLiteral("Temporary");QVERIFY(r.saveProfile(p));Server s;s.profileId=p.id;s.name=QStringLiteral("Node");s.protocol=QStringLiteral("vmess");s.address=QStringLiteral("node.example.net");s.port=443;QVERIFY(r.saveServer(s));QVERIFY(r.removeProfile(p.id));QVERIFY(r.servers(p.id).isEmpty());}
    void storesAndUpdatesSubscriptionsPerProfile(){QTemporaryDir d;ProfileRepository r(d.filePath(QStringLiteral("profiles.sqlite")));
        installRepositoryTestKey(r);QVERIFY(r.isOpen());Profile p;p.name=QStringLiteral("Subscriptions");QVERIFY(r.saveProfile(p));Subscription s;s.profileId=p.id;s.name=QStringLiteral("Provider");s.url=QStringLiteral("https://sub.example.net/list");s.updateIntervalMinutes=120;QVERIFY2(r.saveSubscription(s),qPrintable(r.lastError()));QCOMPARE(r.subscriptions(p.id).size(),1);QVERIFY(r.markSubscriptionUpdated(s.id,QStringLiteral("2026-11-29T12:00:00Z")));QCOMPARE(r.subscriptions(p.id).first().lastUpdatedUtc,QStringLiteral("2026-11-29T12:00:00Z"));s.url=QStringLiteral("https://sub.example.net/updated");QVERIFY(r.saveSubscription(s));QVERIFY(r.subscriptions(p.id).first().lastUpdatedUtc.isEmpty());QVERIFY(r.removeSubscription(s.id));QVERIFY(r.subscriptions(p.id).isEmpty());}
    void replacesSubscriptionServersWithoutDuplicates(){QTemporaryDir d;ProfileRepository r(d.filePath(QStringLiteral("profiles.sqlite")));
        installRepositoryTestKey(r);QVERIFY(r.isOpen());Profile p;p.name=QStringLiteral("Profile");QVERIFY(r.saveProfile(p));Subscription sub;sub.profileId=p.id;sub.name=QStringLiteral("Feed");sub.url=QStringLiteral("https://sub.example.net");QVERIFY(r.saveSubscription(sub));Server first;first.id=QUuid::createUuidV5(p.id,QByteArray("one"));first.name=QStringLiteral("One");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("one.example.net");first.port=443;QVERIFY(r.replaceSubscriptionServers(sub.id,p.id,{first}));QCOMPARE(r.servers(p.id).size(),1);Server second;second.id=QUuid::createUuidV5(p.id,QByteArray("two"));second.name=QStringLiteral("Two");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("two.example.net");second.port=443;QVERIFY(r.replaceSubscriptionServers(sub.id,p.id,{second}));QCOMPARE(r.servers(p.id).size(),1);QCOMPARE(r.servers(p.id).first().name,QStringLiteral("Two"));}
    void subscriptionRefreshPreservesServerIdsForUnchangedServers(){
        QTemporaryDir d;ProfileRepository r(d.filePath(QStringLiteral("sub-id-preserve.sqlite")));
        installRepositoryTestKey(r);QVERIFY(r.isOpen());
        Profile p;p.name=QStringLiteral("Profile");QVERIFY(r.saveProfile(p));
        Subscription sub;sub.profileId=p.id;sub.name=QStringLiteral("Feed");sub.url=QStringLiteral("https://sub.example.net");QVERIFY(r.saveSubscription(sub));
        
        // First refresh with two servers
        Server s1;s1.id=QUuid::createUuidV5(sub.id,QByteArray("server1"));s1.name=QStringLiteral("Server 1");s1.protocol=QStringLiteral("vless");s1.address=QStringLiteral("1.example.net");s1.port=443;
        Server s2;s2.id=QUuid::createUuidV5(sub.id,QByteArray("server2"));s2.name=QStringLiteral("Server 2");s2.protocol=QStringLiteral("trojan");s2.address=QStringLiteral("2.example.net");s2.port=443;
        QVERIFY(r.replaceSubscriptionServers(sub.id,p.id,{s1,s2}));
        const auto servers1=r.servers(p.id);
        QCOMPARE(servers1.size(),2);
        const QUuid id1=servers1[0].id;
        const QUuid id2=servers1[1].id;
        
        // Second refresh with same servers (different order) + one new
        Server s2_again;s2_again.id=QUuid();s2_again.name=QStringLiteral("Server 2");s2_again.protocol=QStringLiteral("trojan");s2_again.address=QStringLiteral("2.example.net");s2_again.port=443;
        Server s1_again;s1_again.id=QUuid();s1_again.name=QStringLiteral("Server 1");s1_again.protocol=QStringLiteral("vless");s1_again.address=QStringLiteral("1.example.net");s1_again.port=443;
        Server s3;s3.id=QUuid::createUuidV5(sub.id,QByteArray("server3"));s3.name=QStringLiteral("Server 3");s3.protocol=QStringLiteral("vmess");s3.address=QStringLiteral("3.example.net");s3.port=443;
        QVERIFY2(r.replaceSubscriptionServers(sub.id,p.id,{s2_again,s1_again,s3}), qPrintable(r.lastError()));
        
        const auto servers2=r.servers(p.id);
        QCOMPARE(servers2.size(),3);
        // Verify s1 and s2 kept their IDs
        QUuid foundId1, foundId2, foundId3;
        for(const auto& s: servers2){
            if(s.address=="1.example.net") foundId1=s.id;
            else if(s.address=="2.example.net") foundId2=s.id;
            else if(s.address=="3.example.net") foundId3=s.id;
        }
        QCOMPARE(foundId1,id1); // s1 preserved
        QCOMPARE(foundId2,id2); // s2 preserved
        QVERIFY(foundId3!=id1 && foundId3!=id2); // s3 is new
    }
    void subscriptionRefreshCannotSilentlyBreakProxyChains(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("subscription-chain.sqlite")));
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile profile;profile.name=QStringLiteral("Subscription Chain");QVERIFY(repository.saveProfile(profile));
        Subscription subscription;subscription.profileId=profile.id;subscription.name=QStringLiteral("Provider");subscription.url=QStringLiteral("https://provider.example.net/list");QVERIFY(repository.saveSubscription(subscription));
        Server first;first.id=QUuid::createUuidV5(subscription.id,QByteArray("first"));first.name=QStringLiteral("Feed hop one");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("one.example.net");first.port=443;
        Server second;second.id=QUuid::createUuidV5(subscription.id,QByteArray("second"));second.name=QStringLiteral("Feed hop two");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("two.example.net");second.port=443;
        QVERIFY(repository.replaceSubscriptionServers(subscription.id,profile.id,{first,second}));
        Server chain;chain.profileId=profile.id;chain.name=QStringLiteral("Protected route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        QVERIFY(repository.saveServer(chain));
        QVERIFY(!repository.replaceSubscriptionServers(subscription.id,profile.id,{second}));
        QVERIFY(repository.lastError().contains(QStringLiteral("Proxy Chain")));
        const auto servers=repository.servers(profile.id);QCOMPARE(servers.size(),3);
        QVERIFY(std::any_of(servers.cbegin(),servers.cend(),[&](const Server& server){return server.id==first.id;}));
        QVERIFY(std::any_of(servers.cbegin(),servers.cend(),[&](const Server& server){return server.id==chain.id;}));
    }
    void subscriptionRefreshProtectsInstanceAssignments(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        DatabaseConnection connection(directory.filePath(QStringLiteral("subscription-assignment-refresh.sqlite")));
        QVERIFY2(connection.isOpen(),qPrintable(connection.lastError()));
        InstanceRepository instances(connection.database());QVERIFY2(instances.isOpen(),qPrintable(instances.lastError()));
        ProfileRepository profiles(connection.database());
        installRepositoryTestKey(profiles);QVERIFY2(profiles.isOpen(),qPrintable(profiles.lastError()));
        Profile profile;profile.name=QStringLiteral("Assigned subscription");QVERIFY(profiles.saveProfile(profile));
        Subscription subscription;subscription.profileId=profile.id;subscription.name=QStringLiteral("Provider");subscription.url=QStringLiteral("https://provider.example.net/assigned");QVERIFY(profiles.saveSubscription(subscription));
        Server oldServer;oldServer.id=QUuid::createUuidV5(subscription.id,QByteArray("old"));oldServer.name=QStringLiteral("Old endpoint");oldServer.protocol=QStringLiteral("vless");oldServer.address=QStringLiteral("old.example.net");oldServer.port=443;
        QVERIFY(profiles.replaceSubscriptionServers(subscription.id,profile.id,{oldServer}));
        Instance instance;instance.name=QStringLiteral("Uses subscription server");instance.profileId=profile.id;instance.serverId=oldServer.id;QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        Server newServer;newServer.id=QUuid::createUuidV5(subscription.id,QByteArray("new"));newServer.name=QStringLiteral("New endpoint");newServer.protocol=QStringLiteral("vless");newServer.address=QStringLiteral("new.example.net");newServer.port=443;
        QVERIFY(!profiles.replaceSubscriptionServers(subscription.id,profile.id,{newServer}));
        QVERIFY(profiles.lastError().contains(QStringLiteral("assigned to Instance")));
        QCOMPARE(profiles.servers(profile.id).size(),1);
        QCOMPARE(profiles.servers(profile.id).first().id,oldServer.id);
        instance.serverId={};instance.chainServerIds={oldServer.id};QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        QVERIFY(!profiles.replaceSubscriptionServers(subscription.id,profile.id,{newServer}));
        QVERIFY(profiles.lastError().contains(QStringLiteral("Chain assigned to Instance")));
        instance.chainServerIds.clear();QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        QVERIFY(profiles.replaceSubscriptionServers(subscription.id,profile.id,{newServer}));
        QCOMPARE(profiles.servers(profile.id).size(),1);
        QCOMPARE(profiles.servers(profile.id).first().id,newServer.id);
    }

    void removingSubscriptionProtectsInstancesAndProxyChains(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        DatabaseConnection connection(directory.filePath(QStringLiteral("subscription-assignment-remove.sqlite")));
        QVERIFY2(connection.isOpen(),qPrintable(connection.lastError()));
        InstanceRepository instances(connection.database());QVERIFY2(instances.isOpen(),qPrintable(instances.lastError()));
        ProfileRepository profiles(connection.database());
        installRepositoryTestKey(profiles);QVERIFY2(profiles.isOpen(),qPrintable(profiles.lastError()));
        Profile profile;profile.name=QStringLiteral("Protected subscription");QVERIFY(profiles.saveProfile(profile));
        Subscription subscription;subscription.profileId=profile.id;subscription.name=QStringLiteral("Provider");subscription.url=QStringLiteral("https://provider.example.net/remove");QVERIFY(profiles.saveSubscription(subscription));
        Server server;server.id=QUuid::createUuidV5(subscription.id,QByteArray("node"));server.name=QStringLiteral("Subscription node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("node.example.net");server.port=443;
        QVERIFY(profiles.replaceSubscriptionServers(subscription.id,profile.id,{server}));
        Instance instance;instance.name=QStringLiteral("Direct user");instance.profileId=profile.id;instance.serverId=server.id;QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        QVERIFY(!profiles.removeSubscription(subscription.id));
        QVERIFY(profiles.lastError().contains(QStringLiteral("assigned to Instance")));
        instance.serverId={};instance.chainServerIds={server.id};QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        QVERIFY(!profiles.removeSubscription(subscription.id));
        QVERIFY(profiles.lastError().contains(QStringLiteral("Chain assigned to Instance")));
        instance.chainServerIds.clear();QVERIFY2(instances.save(instance),qPrintable(instances.lastError()));
        Server chain;chain.profileId=profile.id;chain.name=QStringLiteral("Dependent route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{server.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        QVERIFY(profiles.saveServer(chain));
        QVERIFY(!profiles.removeSubscription(subscription.id));
        QVERIFY(profiles.lastError().contains(QStringLiteral("Proxy Chain")));
        QVERIFY(profiles.removeServer(chain.id));
        QVERIFY(profiles.removeSubscription(subscription.id));
        QVERIFY(profiles.servers(profile.id).isEmpty());
        QVERIFY(profiles.subscriptions(profile.id).isEmpty());
    }

    void rollsBackPartialProfileSchemaUpgrade(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("broken-profile.sqlite"));
        const QString connection=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);db.setDatabaseName(path);QVERIFY(db.open());
            QSqlQuery q(db);QVERIFY(q.exec(QStringLiteral("CREATE TABLE servers(id TEXT PRIMARY KEY NOT NULL,name TEXT NOT NULL)")));
            db.close();db=QSqlDatabase();
        }
        QSqlDatabase::removeDatabase(connection);
        {ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());QVERIFY(!repository.lastError().isEmpty());QCOMPARE(repository.schemaVersion(),0);}
        const QString verifyConnection=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),verifyConnection);db.setDatabaseName(path);QVERIFY(db.open());
            QSqlQuery q(db);QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='profile_schema_migrations'")));QVERIFY(!q.next());
            QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='profiles'")));QVERIFY(!q.next());
            QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='subscriptions'")));QVERIFY(!q.next());
            db.close();db=QSqlDatabase();
        }
        QSqlDatabase::removeDatabase(verifyConnection);
    }
    void rejectsUnsafeSubscriptionUrl(){QTemporaryDir d;ProfileRepository r(d.filePath(QStringLiteral("profiles.sqlite")));
        installRepositoryTestKey(r);QVERIFY(r.isOpen());Profile p;p.name=QStringLiteral("Test");QVERIFY(r.saveProfile(p));Subscription s;s.profileId=p.id;s.name=QStringLiteral("Bad");s.url=QStringLiteral("file:///etc/passwd");QVERIFY(!r.saveSubscription(s));}

    void atomicallySavesImportedProfileNetworkSettingsAndServers() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("profile-import.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));

        Profile profile;
        profile.name = QStringLiteral("Imported network profile");
        QVERIFY(repository.saveProfile(profile));
        profile.dnsJson = QStringLiteral(R"({"servers":["9.9.9.9","149.112.112.112"]})");
        profile.routingRulesJson = QStringLiteral(R"({"domainStrategy":"IPIfNonMatch","rules":[{"type":"field","outboundTag":"proxy"}]})");

        Server server;
        server.profileId = profile.id;
        server.name = QStringLiteral("Imported VLESS");
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("node.example.net");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{}"})");

        QVERIFY2(repository.saveProfileAndServersAtomically(profile, {server}), qPrintable(repository.lastError()));
        const auto profiles = repository.profiles();
        QCOMPARE(profiles.size(), 1);
        QCOMPARE(profiles.first().dnsJson, profile.dnsJson);
        QCOMPARE(profiles.first().routingRulesJson, profile.routingRulesJson);
        QCOMPARE(repository.servers(profile.id).size(), 1);
    }

    void rollsBackImportedProfileSettingsWhenAServerFails() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("profile-import-rollback.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));

        Profile profile;
        profile.name = QStringLiteral("Rollback profile");
        profile.dnsJson = QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})");
        profile.routingRulesJson = QStringLiteral("[]");
        QVERIFY(repository.saveProfile(profile));
        const QString originalDns = profile.dnsJson;
        const QString originalRouting = profile.routingRulesJson;
        profile.dnsJson = QStringLiteral(R"({"servers":["8.8.8.8"]})");
        profile.routingRulesJson = QStringLiteral(R"({"domainStrategy":"UseIPv4","rules":[]})");

        Server invalid;
        invalid.profileId = profile.id;
        invalid.name = QStringLiteral("Invalid subscription-owned server");
        invalid.protocol = QStringLiteral("vless");
        invalid.address = QStringLiteral("node.example.net");
        invalid.port = 443;
        invalid.subscriptionId = QUuid::createUuid();

        QVERIFY(!repository.saveProfileAndServersAtomically(profile, {invalid}));
        const auto restored = repository.profiles();
        QCOMPARE(restored.size(), 1);
        QCOMPARE(restored.first().dnsJson, originalDns);
        QCOMPARE(restored.first().routingRulesJson, originalRouting);
        QVERIFY(repository.servers(profile.id).isEmpty());
    }

    void atomicallyRollsBackProfileServerBatchOnFailure() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("atomic-import.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Profile profile; profile.name = QStringLiteral("Atomic import"); QVERIFY(repository.saveProfile(profile));

        Server first; first.id = QUuid::createUuid(); first.profileId = profile.id;
        first.name = QStringLiteral("First"); first.protocol = QStringLiteral("vless");
        first.address = QStringLiteral("first.example.net"); first.port = 443;
        Server invalid; invalid.id = QUuid::createUuid(); invalid.profileId = profile.id;
        invalid.name = QStringLiteral("Second"); invalid.protocol = QStringLiteral("trojan");
        invalid.address = QStringLiteral("second.example.net"); invalid.port = 443;
        invalid.subscriptionId = QUuid::createUuid(); // Foreign key does not exist.

        QVERIFY(!repository.saveServersAtomically({first, invalid}));
        QVERIFY(repository.servers(profile.id).isEmpty());
    }

    void storesProxyChainAsAProfileServerEntry(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("chain-entry.sqlite")));
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile profile;profile.name=QStringLiteral("Chain workspace");QVERIFY(repository.saveProfile(profile));
        Server first;first.profileId=profile.id;first.name=QStringLiteral("Hop one");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("one.example.net");first.port=443;QVERIFY(repository.saveServer(first));
        Server second;second.profileId=profile.id;second.name=QStringLiteral("Hop two");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("two.example.net");second.port=443;QVERIFY(repository.saveServer(second));
        Server chain;chain.profileId=profile.id;chain.name=QStringLiteral("Office route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));
        QVERIFY2(repository.saveServer(chain),qPrintable(repository.lastError()));
        const auto entries=repository.servers(profile.id);QCOMPARE(entries.size(),3);const auto saved=std::find_if(entries.cbegin(),entries.cend(),[&](const Server& item){return item.id==chain.id;});
        QVERIFY(saved!=entries.cend());QCOMPARE(saved->protocol,QStringLiteral("chain"));QCOMPARE(QJsonDocument::fromJson(saved->settingsJson.toUtf8()).object().value(QStringLiteral("serverIds")).toArray().size(),2);
    }

    void loadsServersAcrossProfilesInOneCollection(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("all-servers.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile first;first.name=QStringLiteral("First profile");QVERIFY(repository.saveProfile(first));
        Profile second;second.name=QStringLiteral("Second profile");QVERIFY(repository.saveProfile(second));
        Server a;a.profileId=first.id;a.name=QStringLiteral("A");a.protocol=QStringLiteral("vless");a.address=QStringLiteral("a.example.net");a.port=443;QVERIFY(repository.saveServer(a));
        Server b;b.profileId=second.id;b.name=QStringLiteral("B");b.protocol=QStringLiteral("trojan");b.address=QStringLiteral("b.example.net");b.port=443;QVERIFY(repository.saveServer(b));
        const auto all=repository.allServers();QCOMPARE(all.size(),2);
        const auto firstServer=std::find_if(all.cbegin(),all.cend(),[&](const Server& item){return item.id==a.id;});
        const auto secondServer=std::find_if(all.cbegin(),all.cend(),[&](const Server& item){return item.id==b.id;});
        QVERIFY(firstServer!=all.cend());QCOMPARE(firstServer->profileId,first.id);
        QVERIFY(secondServer!=all.cend());QCOMPARE(secondServer->profileId,second.id);
    }

    void persistsPinnedServersAndTheirOrder(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("pinned.sqlite"));
        QUuid profileId,firstId,secondId;
        {
            ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            Profile profile;profile.name=QStringLiteral("Pinned profile");profileId=profile.id;QVERIFY(repository.saveProfile(profile));
            Server first;first.profileId=profileId;first.name=QStringLiteral("First");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("first.example.net");first.port=443;firstId=first.id;QVERIFY(repository.saveServer(first));
            Server second;second.profileId=profileId;second.name=QStringLiteral("Second");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("second.example.net");second.port=443;secondId=second.id;QVERIFY(repository.saveServer(second));
            QVERIFY(repository.setServerPinned(firstId,true));QVERIFY(repository.setServerPinned(secondId,true));
            QVERIFY(repository.reorderPinnedServers(profileId,{secondId,firstId}));
            const auto ordered=repository.servers(profileId);QCOMPARE(ordered.size(),2);QCOMPARE(ordered.at(0).id,secondId);QVERIFY(ordered.at(0).pinned);QCOMPARE(ordered.at(0).pinnedOrder,0);QCOMPARE(ordered.at(1).id,firstId);QCOMPARE(ordered.at(1).pinnedOrder,1);
        }
        {
            ProfileRepository repository(path);
        installRepositoryTestKey(repository);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            const auto ordered=repository.servers(profileId);QCOMPARE(ordered.size(),2);QCOMPARE(ordered.at(0).id,secondId);QCOMPARE(ordered.at(1).id,firstId);
            QVERIFY(repository.setServerPinned(secondId,false));const auto unpinned=repository.servers(profileId);QCOMPARE(unpinned.last().id,secondId);QVERIFY(!unpinned.last().pinned);
        }
    }

    void rejectsPinnedReorderWithForeignOrDuplicateIds(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("pinned-validation.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("One");QVERIFY(repository.saveProfile(profile));
        Profile other;other.name=QStringLiteral("Two");QVERIFY(repository.saveProfile(other));
        Server server;server.profileId=profile.id;server.name=QStringLiteral("Pinned");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("node.example.net");server.port=443;QVERIFY(repository.saveServer(server));QVERIFY(repository.setServerPinned(server.id,true));
        QVERIFY(!repository.reorderPinnedServers(profile.id,{server.id,server.id}));
        QVERIFY(!repository.reorderPinnedServers(other.id,{server.id}));
        QCOMPARE(repository.servers(profile.id).first().pinnedOrder,0);
    }

    void rejectsPartialPinnedReorder(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("pinned-partial.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Pinned");QVERIFY(repository.saveProfile(profile));
        Server first;first.profileId=profile.id;first.name=QStringLiteral("First");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("first.example.net");first.port=443;QVERIFY(repository.saveServer(first));
        Server second;second.profileId=profile.id;second.name=QStringLiteral("Second");second.protocol=QStringLiteral("vless");second.address=QStringLiteral("second.example.net");second.port=443;QVERIFY(repository.saveServer(second));
        QVERIFY(repository.setServerPinned(first.id,true));QVERIFY(repository.setServerPinned(second.id,true));
        QVERIFY(!repository.reorderPinnedServers(profile.id,{first.id}));
        const auto servers=repository.servers(profile.id);QVERIFY(servers.at(0).pinned);QVERIFY(servers.at(1).pinned);
    }

    void pinningSubscriptionServerPreservesSubscriptionOwnership(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("pinned-subscription-owner.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Subscription");QVERIFY(repository.saveProfile(profile));
        Subscription subscription;subscription.profileId=profile.id;subscription.name=QStringLiteral("Feed");subscription.url=QStringLiteral("https://feed.example.net/list");QVERIFY(repository.saveSubscription(subscription));
        Server server;server.profileId=profile.id;server.subscriptionId=subscription.id;server.name=QStringLiteral("Feed node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("node.example.net");server.port=443;QVERIFY(repository.saveServer(server));
        QVERIFY(repository.setServerPinned(server.id,true));
        const auto servers=repository.servers(profile.id);QCOMPARE(servers.size(),1);QVERIFY(servers.first().pinned);QCOMPARE(servers.first().subscriptionId,subscription.id);
    }

    void legacyFavoriteDetachesSubscriptionServer(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("legacy-favorite.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Subscription");QVERIFY(repository.saveProfile(profile));
        Subscription subscription;subscription.profileId=profile.id;subscription.name=QStringLiteral("Feed");subscription.url=QStringLiteral("https://feed.example.net/list");QVERIFY(repository.saveSubscription(subscription));
        Server server;server.profileId=profile.id;server.subscriptionId=subscription.id;server.name=QStringLiteral("Feed node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("node.example.net");server.port=443;QVERIFY(repository.saveServer(server));
        QVERIFY(repository.setFavorite(server.id,true));
        const auto servers=repository.servers(profile.id);QCOMPARE(servers.size(),1);QVERIFY(servers.first().pinned);QVERIFY(servers.first().subscriptionId.isNull());
    }

    void subscriptionRefreshPreservesPinForStableServerIds(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("pinned-subscription.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Subscription profile");QVERIFY(repository.saveProfile(profile));
        Subscription subscription;subscription.profileId=profile.id;subscription.name=QStringLiteral("Feed");subscription.url=QStringLiteral("https://feed.example.net/list");QVERIFY(repository.saveSubscription(subscription));
        Server server;server.id=QUuid::createUuidV5(profile.id,QByteArray("stable-server"));server.profileId=profile.id;server.name=QStringLiteral("Feed node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("node.example.net");server.port=443;
        QVERIFY(repository.replaceSubscriptionServers(subscription.id,profile.id,{server}));QVERIFY(repository.setServerPinned(server.id,true));
        server.name=QStringLiteral("Feed node renamed");QVERIFY(repository.replaceSubscriptionServers(subscription.id,profile.id,{server}));
        const auto refreshed=repository.servers(profile.id);QCOMPARE(refreshed.size(),1);QCOMPARE(refreshed.first().id,server.id);QVERIFY(refreshed.first().pinned);QCOMPARE(refreshed.first().name,QStringLiteral("Feed node renamed"));
    }

    void exportsAndImportsPortableChainWithDependenciesAcrossProfiles(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("chain-archive.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile source;source.name=QStringLiteral("Source");QVERIFY(repository.saveProfile(source));
        Server first;first.profileId=source.id;first.name=QStringLiteral("Paris");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("paris.example.net");first.port=443;first.settingsJson=QStringLiteral(R"({"id":"11111111-1111-4111-8111-111111111111","encryption":"none"})");QVERIFY(repository.saveServer(first));
        Server dialer;dialer.profileId=source.id;dialer.name=QStringLiteral("Frankfurt");dialer.protocol=QStringLiteral("socks");dialer.address=QStringLiteral("frankfurt.example.net");dialer.port=1080;dialer.settingsJson=QStringLiteral(R"({"username":"user","password":"secret"})");QVERIFY(repository.saveServer(dialer));
        Server second;second.profileId=source.id;second.name=QStringLiteral("Tokyo");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("tokyo.example.net");second.port=8443;
        second.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("password"),QStringLiteral("secret")},{QStringLiteral("dialerServerIds"),QJsonArray{dialer.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(second));
        Server chain;chain.profileId=source.id;chain.name=QStringLiteral("Office route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}},{QStringLiteral("routeTag"),QStringLiteral("office-egress")}}).toJson(QJsonDocument::Compact));
        QVERIFY(repository.saveServer(chain));
        const QJsonDocument archive=repository.exportChain(source.id,chain.id);
        QVERIFY2(archive.isObject(),qPrintable(repository.lastError()));
        QCOMPARE(archive.object().value(QStringLiteral("format")).toString(),QStringLiteral("coredeck.proxy-chain"));
        QCOMPARE(archive.object().value(QStringLiteral("version")).toInt(),2);
        QCOMPARE(archive.object().value(QStringLiteral("hops")).toArray().size(),3);

        Profile target;target.name=QStringLiteral("Target");QVERIFY(repository.saveProfile(target));
        Server existing=first;existing.id=QUuid::createUuid();existing.profileId=target.id;existing.name=QStringLiteral("Existing Paris");
        QVERIFY(repository.saveServer(existing));
        QUuid importedId;
        QVERIFY2(repository.importChain(target.id,archive,&importedId),qPrintable(repository.lastError()));
        QVERIFY(!importedId.isNull());
        const auto importedServers=repository.servers(target.id);QCOMPARE(importedServers.size(),4);
        const auto importedChain=std::find_if(importedServers.cbegin(),importedServers.cend(),[&](const Server& item){return item.id==importedId;});
        QVERIFY(importedChain!=importedServers.cend());QCOMPARE(importedChain->name,QStringLiteral("Office route"));
        const auto importedDefinition=QJsonDocument::fromJson(importedChain->settingsJson.toUtf8()).object();
        QCOMPARE(importedDefinition.value(QStringLiteral("routeTag")).toString(),QStringLiteral("office-egress"));
        const auto mapped=importedDefinition.value(QStringLiteral("serverIds")).toArray();QCOMPARE(mapped.size(),2);
        QCOMPARE(QUuid(mapped.at(0).toString()),existing.id);
        const QUuid importedSecondId(mapped.at(1).toString());QVERIFY(importedSecondId!=second.id);
        const auto secondCopy=std::find_if(importedServers.cbegin(),importedServers.cend(),[&](const Server& item){return item.id==importedSecondId;});
        QVERIFY(secondCopy!=importedServers.cend());QCOMPARE(secondCopy->name,QStringLiteral("Tokyo"));QCOMPARE(secondCopy->address,second.address);
        const auto importedDialerIds=QJsonDocument::fromJson(secondCopy->settingsJson.toUtf8()).object().value(QStringLiteral("dialerServerIds")).toArray();
        QCOMPARE(importedDialerIds.size(),1);
        const QUuid importedDialerId(importedDialerIds.at(0).toString());QVERIFY(importedDialerId!=dialer.id);
        const auto dialerCopy=std::find_if(importedServers.cbegin(),importedServers.cend(),[&](const Server& item){return item.id==importedDialerId;});
        QVERIFY(dialerCopy!=importedServers.cend());QCOMPARE(dialerCopy->name,QStringLiteral("Frankfurt"));
        QCOMPARE(repository.servers(source.id).size(),4);
    }

    void exportsAndImportsStandaloneProfileWithRemappedChainDependencies() {
        QTemporaryDir directory;QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("profile-archive.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Profile source;source.name=QStringLiteral("Workspace");
        source.dnsJson=QStringLiteral(R"({"servers":["9.9.9.9"],"strategy":"prefer_ipv4","futureDnsOption":{"enabled":true}})");
        source.routingRulesJson=QStringLiteral(R"({"domainStrategy":"IPIfNonMatch","rules":[{"type":"field","outboundTag":"proxy","futureRuleField":"keep-me"}],"futureRoutingOption":7})");
        QVERIFY(repository.saveProfile(source));
        Subscription feed;feed.profileId=source.id;feed.name=QStringLiteral("Managed feed");feed.url=QStringLiteral("https://feed.example.net/nodes");QVERIFY(repository.saveSubscription(feed));
        Server first;first.profileId=source.id;first.subscriptionId=feed.id;first.name=QStringLiteral("First hop");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("first.example.net");first.port=443;first.settingsJson=QStringLiteral(R"({"id":"11111111-1111-4111-8111-111111111111"})");first.pinned=true;first.pinnedOrder=0;QVERIFY(repository.saveServer(first));
        Server second;second.profileId=source.id;second.name=QStringLiteral("Second hop");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("second.example.net");second.port=8443;second.settingsJson=QStringLiteral(R"({"password":"secret"})");second.sortOrder=0;QVERIFY(repository.saveServer(second));
        Server routed;routed.profileId=source.id;routed.name=QStringLiteral("Dial-through route");routed.protocol=QStringLiteral("vmess");routed.address=QStringLiteral("routed.example.net");routed.port=443;routed.sortOrder=1;
        routed.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("dialerServerIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(routed));
        Server offlineHop;offlineHop.profileId=source.id;offlineHop.name=QStringLiteral("Offline dependency");offlineHop.protocol=QStringLiteral("socks");offlineHop.address=QStringLiteral("offline.example.net");offlineHop.port=1080;offlineHop.enabled=false;offlineHop.sortOrder=5;QVERIFY(repository.saveServer(offlineHop));
        Server offlineRoute;offlineRoute.profileId=source.id;offlineRoute.name=QStringLiteral("Offline route");offlineRoute.protocol=QStringLiteral("vless");offlineRoute.address=QStringLiteral("offline-route.example.net");offlineRoute.port=443;offlineRoute.enabled=false;offlineRoute.sortOrder=4;
        offlineRoute.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("dialerServerIds"),QJsonArray{offlineHop.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(offlineRoute));
        Server chain;chain.profileId=source.id;chain.name=QStringLiteral("Office route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;chain.pinned=true;chain.pinnedOrder=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(chain));

        const QJsonDocument archive=repository.exportProfile(source.id);
        QVERIFY2(archive.isObject(),qPrintable(repository.lastError()));
        QCOMPARE(archive.object().value(QStringLiteral("format")).toString(),QStringLiteral("coredeck.profile"));
        QCOMPARE(archive.object().value(QStringLiteral("servers")).toArray().size(),6);
        QVERIFY(!archive.object().value(QStringLiteral("subscriptionsIncluded")).toBool());
        const auto archivedProfile=archive.object().value(QStringLiteral("profile")).toObject();
        QCOMPARE(archivedProfile.value(QStringLiteral("dnsJson")).toString(),source.dnsJson);
        QCOMPARE(archivedProfile.value(QStringLiteral("routingRulesJson")).toString(),source.routingRulesJson);
        const auto archivedServers=archive.object().value(QStringLiteral("servers")).toArray();
        for(const auto& value:archivedServers)QVERIFY(!value.toObject().contains(QStringLiteral("subscriptionId")));

        Profile imported;
        QVERIFY2(repository.importProfile(archive,&imported),qPrintable(repository.lastError()));
        QVERIFY(!imported.id.isNull());QVERIFY(imported.id!=source.id);
        QCOMPARE(imported.name,QStringLiteral("Workspace (Imported 1)"));
        QCOMPARE(imported.dnsJson,source.dnsJson);
        QCOMPARE(imported.routingRulesJson,source.routingRulesJson);
        QCOMPARE(repository.subscriptions(imported.id).size(),0);
        const auto importedServers=repository.servers(imported.id);QCOMPARE(importedServers.size(),6);
        QSet<QString> importedNames;for(const auto& server:importedServers)importedNames.insert(server.name);
        QCOMPARE(importedNames,QSet<QString>({QStringLiteral("First hop"),QStringLiteral("Second hop"),QStringLiteral("Dial-through route"),QStringLiteral("Offline dependency"),QStringLiteral("Offline route"),QStringLiteral("Office route")}));
        QHash<QString,Server> byName;for(const auto& server:importedServers)byName.insert(server.name,server);
        const Server importedFirst=byName.value(QStringLiteral("First hop"));
        const Server importedSecond=byName.value(QStringLiteral("Second hop"));
        const Server importedChain=byName.value(QStringLiteral("Office route"));
        const Server importedRouted=byName.value(QStringLiteral("Dial-through route"));
        const Server importedOfflineRoute=byName.value(QStringLiteral("Offline route"));
        const Server importedOfflineHop=byName.value(QStringLiteral("Offline dependency"));
        QVERIFY(!importedFirst.id.isNull());QVERIFY(importedFirst.id!=first.id);QVERIFY(importedFirst.subscriptionId.isNull());
        QVERIFY(importedFirst.pinned);QVERIFY(importedChain.pinned);
        QCOMPARE(importedChain.address,QStringLiteral("chain"));QCOMPARE(importedChain.port,quint16(1));
        const auto mapped=QJsonDocument::fromJson(importedChain.settingsJson.toUtf8()).object().value(QStringLiteral("serverIds")).toArray();
        QCOMPARE(mapped.size(),2);QCOMPARE(QUuid(mapped.at(0).toString()),importedFirst.id);QCOMPARE(QUuid(mapped.at(1).toString()),importedSecond.id);
        const auto remappedDialerIds=QJsonDocument::fromJson(importedRouted.settingsJson.toUtf8()).object().value(QStringLiteral("dialerServerIds")).toArray();
        QCOMPARE(remappedDialerIds.size(),1);QCOMPARE(QUuid(remappedDialerIds.at(0).toString()),importedFirst.id);
        QVERIFY(!importedOfflineRoute.enabled);QVERIFY(!importedOfflineHop.enabled);
        const auto offlineDialerIds=QJsonDocument::fromJson(importedOfflineRoute.settingsJson.toUtf8()).object().value(QStringLiteral("dialerServerIds")).toArray();
        QCOMPARE(offlineDialerIds.size(),1);QCOMPARE(QUuid(offlineDialerIds.at(0).toString()),importedOfflineHop.id);
        QCOMPARE(repository.profiles().size(),2);
    }

    void rejectsIncompleteProfileArchiveWithoutPartialImport() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("profile-archive-invalid.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile source;source.name=QStringLiteral("Source");QVERIFY(repository.saveProfile(source));
        Server first;first.profileId=source.id;first.name=QStringLiteral("First");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("first.example.net");first.port=443;QVERIFY(repository.saveServer(first));
        Server second;second.profileId=source.id;second.name=QStringLiteral("Second");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("second.example.net");second.port=443;QVERIFY(repository.saveServer(second));
        Server chain;chain.profileId=source.id;chain.name=QStringLiteral("Route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(chain));
        QJsonObject archive=repository.exportProfile(source.id).object();QVERIFY(!archive.isEmpty());
        QJsonArray servers=archive.value(QStringLiteral("servers")).toArray();
        for(qsizetype i=servers.size()-1;i>=0;--i){if(servers.at(i).toObject().value(QStringLiteral("sourceId")).toString()==first.id.toString(QUuid::WithoutBraces)){servers.removeAt(i);break;}}
        archive.insert(QStringLiteral("servers"),servers);
        Profile imported;QVERIFY(!repository.importProfile(QJsonDocument(archive),&imported));
        const QString importError = repository.lastError();
        QVERIFY(imported.id.isNull());QCOMPARE(repository.profiles().size(),1);QCOMPARE(repository.servers(source.id).size(),3);
        QVERIFY(importError.contains(QStringLiteral("missing")));
    }

    void protectsDialThroughDependenciesWhenDisablingOrRemovingServers() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("dial-through-dependencies.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Workspace");QVERIFY(repository.saveProfile(profile));
        Server dialer;dialer.profileId=profile.id;dialer.name=QStringLiteral("Dialer");dialer.protocol=QStringLiteral("socks");dialer.address=QStringLiteral("dialer.example.net");dialer.port=1080;QVERIFY(repository.saveServer(dialer));
        Server routed;routed.profileId=profile.id;routed.name=QStringLiteral("Routed");routed.protocol=QStringLiteral("vless");routed.address=QStringLiteral("routed.example.net");routed.port=443;
        routed.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("dialerServerIds"),QJsonArray{dialer.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(routed));
        Server disabled=dialer;disabled.enabled=false;QVERIFY(!repository.saveServer(disabled));
        QVERIFY(repository.lastError().contains(QStringLiteral("dial-through")));
        QVERIFY(!repository.removeServer(dialer.id));
        QVERIFY(repository.lastError().contains(QStringLiteral("dial-through")));
        QVERIFY2(repository.removeServers({routed.id,dialer.id}),qPrintable(repository.lastError()));
        QVERIFY(repository.servers(profile.id).isEmpty());
    }

    void rejectsMalformedProxyChainArchivesWithoutPartialImport(){
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("chain-archive-invalid.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile target;target.name=QStringLiteral("Target");QVERIFY(repository.saveProfile(target));
        QJsonDocument invalid(QJsonObject{
            {QStringLiteral("format"),QStringLiteral("coredeck.proxy-chain")},
            {QStringLiteral("version"),1},
            {QStringLiteral("chain"),QJsonObject{
                {QStringLiteral("name"),QStringLiteral("Broken")},
                {QStringLiteral("settings"),QJsonObject{{QStringLiteral("serverIds"),QJsonArray{QStringLiteral("11111111-1111-4111-8111-111111111111"),QStringLiteral("22222222-2222-4222-8222-222222222222")}}}}
            }},
            {QStringLiteral("hops"),QJsonArray{QJsonObject{
                {QStringLiteral("sourceId"),QStringLiteral("11111111-1111-4111-8111-111111111111")},
                {QStringLiteral("name"),QStringLiteral("Only hop")},{QStringLiteral("protocol"),QStringLiteral("vless")},
                {QStringLiteral("address"),QStringLiteral("only.example.net")},{QStringLiteral("port"),443},
                {QStringLiteral("settings"),QJsonObject{}},{QStringLiteral("enabled"),true}
            }}}
        });
        QUuid importedId;QVERIFY(!repository.importChain(target.id,invalid,&importedId));
        const QString importError = repository.lastError();
        QVERIFY(importedId.isNull());QVERIFY(repository.servers(target.id).isEmpty());
        QVERIFY(importError.contains(QStringLiteral("incomplete")));
    }

        void rejectsProxyChainArchiveWithMissingDialThroughDependency() {
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("chain-dialer-missing.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile source;source.name=QStringLiteral("Source");QVERIFY(repository.saveProfile(source));
        Server first;first.profileId=source.id;first.name=QStringLiteral("First");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("first.example.net");first.port=443;QVERIFY(repository.saveServer(first));
        Server dialer;dialer.profileId=source.id;dialer.name=QStringLiteral("Dialer");dialer.protocol=QStringLiteral("socks");dialer.address=QStringLiteral("dialer.example.net");dialer.port=1080;QVERIFY(repository.saveServer(dialer));
        Server second;second.profileId=source.id;second.name=QStringLiteral("Second");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("second.example.net");second.port=443;
        second.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("dialerServerIds"),QJsonArray{dialer.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(second));
        Server chain;chain.profileId=source.id;chain.name=QStringLiteral("Route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(chain));
        QJsonObject archive=repository.exportChain(source.id,chain.id).object();QVERIFY(!archive.isEmpty());
        QJsonArray hops=archive.value(QStringLiteral("hops")).toArray();
        for(qsizetype i=hops.size()-1;i>=0;--i){if(hops.at(i).toObject().value(QStringLiteral("sourceId")).toString()==dialer.id.toString(QUuid::WithoutBraces)){hops.removeAt(i);break;}}
        archive.insert(QStringLiteral("hops"),hops);
        Profile target;target.name=QStringLiteral("Target");QVERIFY(repository.saveProfile(target));
        QUuid importedId;QVERIFY(!repository.importChain(target.id,QJsonDocument(archive),&importedId));
        const QString importError = repository.lastError();
        QVERIFY(importedId.isNull());QVERIFY(repository.servers(target.id).isEmpty());
        QVERIFY(importError.contains(QStringLiteral("missing")));
    }

    void removesChainsAndTheirHopsAtomicallyOrRejectsBrokenDependencies(){
        QTemporaryDir directory;ProfileRepository repository(directory.filePath(QStringLiteral("bulk-chain-delete.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Workspace");QVERIFY(repository.saveProfile(profile));
        Server first;first.profileId=profile.id;first.name=QStringLiteral("First");first.protocol=QStringLiteral("vless");first.address=QStringLiteral("first.example.net");first.port=443;QVERIFY(repository.saveServer(first));
        Server second;second.profileId=profile.id;second.name=QStringLiteral("Second");second.protocol=QStringLiteral("trojan");second.address=QStringLiteral("second.example.net");second.port=443;QVERIFY(repository.saveServer(second));
        Server chain;chain.profileId=profile.id;chain.name=QStringLiteral("Route");chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
        chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),QJsonArray{first.id.toString(QUuid::WithoutBraces),second.id.toString(QUuid::WithoutBraces)}}}).toJson(QJsonDocument::Compact));QVERIFY(repository.saveServer(chain));
        QVERIFY(!repository.removeServers({first.id}));
        QCOMPARE(repository.servers(profile.id).size(),3);
        QVERIFY(!repository.removeServers({first.id,chain.id,QUuid::createUuid()}));
        QCOMPARE(repository.servers(profile.id).size(),3);
        QVERIFY2(repository.removeServers({first.id,second.id,chain.id}),qPrintable(repository.lastError()));
        QVERIFY(repository.servers(profile.id).isEmpty());
    }

    void returnsProfileCountsInOneConsistentSummary(){
        QTemporaryDir directory; QVERIFY(directory.isValid());
        ProfileRepository repository(directory.filePath(QStringLiteral("profile-statistics.sqlite")));
        installRepositoryTestKey(repository);
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));

        Profile profile; profile.name = QStringLiteral("Statistics profile");
        QVERIFY(repository.saveProfile(profile));
        Subscription subscription; subscription.profileId = profile.id;
        subscription.name = QStringLiteral("Feed");
        subscription.url = QStringLiteral("https://feed.example.net/list");
        QVERIFY(repository.saveSubscription(subscription));

        Server manual; manual.profileId = profile.id; manual.name = QStringLiteral("Manual");
        manual.protocol = QStringLiteral("vless"); manual.address = QStringLiteral("manual.example.net");
        manual.port = 443; QVERIFY(repository.saveServer(manual));
        Server imported; imported.profileId = profile.id; imported.subscriptionId = subscription.id;
        imported.name = QStringLiteral("Imported"); imported.protocol = QStringLiteral("trojan");
        imported.address = QStringLiteral("imported.example.net"); imported.port = 443;
        QVERIFY(repository.saveServer(imported));

        const auto statistics = repository.profileStatistics();
        QVERIFY(statistics.contains(profile.id.toString(QUuid::WithoutBraces)));
        const QVariantMap counts = statistics.value(profile.id.toString(QUuid::WithoutBraces));
        QCOMPARE(counts.value(QStringLiteral("serverCount")).toInt(), 2);
        QCOMPARE(counts.value(QStringLiteral("subscriptionCount")).toInt(), 1);
        QCOMPARE(counts.value(QStringLiteral("manualServersCount")).toInt(), 1);
        QCOMPARE(counts.value(QStringLiteral("subscriptionServersCount")).toInt(), 1);
        QCOMPARE(counts.value(QStringLiteral("firstSubscriptionId")).toString(),
                 subscription.id.toString(QUuid::WithoutBraces));
        QCOMPARE(counts.value(QStringLiteral("firstSubscriptionName")).toString(), QStringLiteral("Feed"));
        QCOMPARE(counts.value(QStringLiteral("firstSubscriptionUrl")).toString(),
                 QStringLiteral("https://feed.example.net/list"));
        const auto perSubscription = repository.subscriptionServerCounts(profile.id);
        QCOMPARE(perSubscription.value(subscription.id.toString(QUuid::WithoutBraces)), 1);
    }

    void removingSubscriptionRemovesOwnedServers(){
        QTemporaryDir d;ProfileRepository repository(d.filePath(QStringLiteral("subscriptions.sqlite")));
        installRepositoryTestKey(repository);QVERIFY(repository.isOpen());
        Profile profile;profile.name=QStringLiteral("Subscription profile");QVERIFY(repository.saveProfile(profile));
        Subscription subscription;subscription.profileId=profile.id;subscription.name=QStringLiteral("Feed");subscription.url=QStringLiteral("https://feed.example.net/list");QVERIFY(repository.saveSubscription(subscription));
        Server server;server.profileId=profile.id;server.subscriptionId=subscription.id;server.name=QStringLiteral("Feed node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("node.example.net");server.port=443;
        QVERIFY(repository.saveServer(server));QCOMPARE(repository.servers(profile.id).size(),1);
        QVERIFY(repository.removeSubscription(subscription.id));QVERIFY(repository.subscriptions(profile.id).isEmpty());QVERIFY(repository.servers(profile.id).isEmpty());
    }
};
QTEST_GUILESS_MAIN(ProfileRepositoryTests)
#include "test_profile_repository.moc"
