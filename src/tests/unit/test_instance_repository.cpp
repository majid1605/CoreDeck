#include "infrastructure/instance_repository.h"
#include "infrastructure/profile_repository.h"
#include "infrastructure/database_connection.h"
#include <QTemporaryDir>
#include <QTest>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
using namespace coredeck;
namespace {
void installProfileRepositoryTestKey(ProfileRepository& repository)
{
    repository.setCredentialKeyProviderForTesting([](QString*) {
        QByteArray key(32, '\\0');
        for (int i = 0; i < key.size(); ++i) key[i] = static_cast<char>(0x31 + i);
        return key;
    });
}
}
class InstanceRepositoryTests final:public QObject{
    Q_OBJECT
private slots:
    void createsDatabaseAndPersistsInstance(){QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("coredeck.sqlite"));QUuid id,profileId,serverId;QList<QUuid> chainIds;bool autoStart=false;{
        InstanceRepository r(path);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));Instance x;x.name=QStringLiteral("Default");x.socksPort=12080;x.httpPort=12081;x.profileId=profileId=QUuid::createUuid();x.serverId=serverId=QUuid::createUuid();chainIds={QUuid::createUuid(),QUuid::createUuid()};x.chainServerIds=chainIds;x.autoStart=autoStart=true;id=x.id;QVERIFY2(r.save(x),qPrintable(r.lastError()));QCOMPARE(r.all().size(),1);const auto loaded=r.find(id);QVERIFY(loaded.has_value());QCOMPARE(loaded->name,QStringLiteral("Default"));QCOMPARE(loaded->coreType,CoreType::Xray);QCOMPARE(loaded->profileId,profileId);QCOMPARE(loaded->serverId,serverId);}
        {InstanceRepository r(path);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));const auto loaded=r.find(id);QVERIFY(loaded.has_value());QCOMPARE(loaded->socksPort,quint16(12080));QCOMPARE(loaded->httpPort,quint16(12081));QCOMPARE(loaded->profileId,profileId);QCOMPARE(loaded->serverId,serverId);QCOMPARE(loaded->chainServerIds,chainIds);QCOMPARE(loaded->autoStart,autoStart);QCOMPARE(loaded->dnsJson,QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})"));QCOMPARE(loaded->routingRulesJson,QStringLiteral("[]"));}}
    void persistsConcordCoreTypeAndClashYaml() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("concord-instance.sqlite"));
        const QUuid id = QUuid::createUuid();
        const QString yaml = QStringLiteral("mixed-port: 10808\nproxies: []\nproxy-groups: []\nrules: []\n");
        {
            InstanceRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            Instance instance; instance.id = id; instance.name = QStringLiteral("Concord profile");
            instance.coreType = CoreType::Concord; instance.rawConfig = yaml;
            QVERIFY2(repository.save(instance), qPrintable(repository.lastError()));
        }
        {
            InstanceRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            const auto restored = repository.find(id);
            QVERIFY(restored.has_value());
            QCOMPARE(restored->coreType, CoreType::Concord);
            QCOMPARE(restored->rawConfig, yaml);
        }
    }

    void rejectsTorInGenericInstanceRepository() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        InstanceRepository repository(directory.filePath(QStringLiteral("generic-instance.sqlite")));
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Instance tor; tor.name = QStringLiteral("Not an Instance"); tor.coreType = CoreType::Tor;
        QVERIFY(!repository.save(tor));
        QVERIFY(repository.lastError().contains(QStringLiteral("standalone service")));
        QVERIFY(repository.all().isEmpty());
    }

    void persistsStableSelectedServerIdAcrossRepositoryRestart() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("selected-server-restart.sqlite"));
        const QUuid profileId = QUuid::createUuid();
        const QUuid serverId = QUuid::createUuid();
        const QUuid instanceId = QUuid::createUuid();
        {
            InstanceRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            Instance instance; instance.id = instanceId; instance.name = QStringLiteral("Selected server");
            instance.profileId = profileId; instance.serverId = serverId;
            QVERIFY2(repository.save(instance), qPrintable(repository.lastError()));
        }
        {
            InstanceRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            const auto restored = repository.find(instanceId);
            QVERIFY(restored.has_value());
            QCOMPARE(restored->profileId, profileId);
            QCOMPARE(restored->serverId, serverId);
            QVERIFY(restored->chainServerIds.isEmpty());
        }
    }

    void rejectsHttpPortCollidingWithDerivedCoreApiPort(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        DatabaseConnection connection(directory.filePath(QStringLiteral("api-port-overlap.sqlite")));
        QVERIFY2(connection.isOpen(),qPrintable(connection.lastError()));
        QSqlQuery create(connection.database());
        QVERIFY(create.exec(QStringLiteral("CREATE TABLE instances(id TEXT PRIMARY KEY NOT NULL,name TEXT NOT NULL COLLATE NOCASE UNIQUE,core_type INTEGER NOT NULL DEFAULT 0,socks_port INTEGER NOT NULL,http_port INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 0,profile_id TEXT NULL,server_id TEXT NULL,chain_json TEXT NOT NULL DEFAULT '[]',auto_start INTEGER NOT NULL DEFAULT 0,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,CHECK(socks_port BETWEEN 1 AND 45535),CHECK(http_port BETWEEN 1 AND 65535),CHECK(socks_port <> http_port))")));
        InstanceRepository repository(connection.database());QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Instance invalid;invalid.name=QStringLiteral("Overlapping API");invalid.socksPort=18080;invalid.httpPort=38080;
        QVERIFY(!repository.save(invalid));
        QSqlQuery directInsert(connection.database());
        directInsert.prepare(QStringLiteral("INSERT INTO instances(id,name,socks_port,http_port) VALUES(:id,:name,:socks,:http)"));
        directInsert.bindValue(QStringLiteral(":id"),QUuid::createUuid().toString(QUuid::WithoutBraces));
        directInsert.bindValue(QStringLiteral(":name"),QStringLiteral("Direct SQL overlap"));
        directInsert.bindValue(QStringLiteral(":socks"),18080);
        directInsert.bindValue(QStringLiteral(":http"),38080);
        QVERIFY(!directInsert.exec());
        QVERIFY(directInsert.lastError().text().contains(QStringLiteral("Instance API port overlaps"))||
                directInsert.lastError().text().contains(QStringLiteral("Instance ports overlap")));
    }

    void preventsApiPortFromCollidingWithOtherInstances(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        InstanceRepository repository(directory.filePath(QStringLiteral("cross-instance-api-port.sqlite")));
        QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        Instance first;first.name=QStringLiteral("API owner");first.socksPort=18080;first.httpPort=18081;
        QVERIFY2(repository.save(first),qPrintable(repository.lastError()));
        Instance second;second.name=QStringLiteral("SOCKS overlaps first API");second.socksPort=38080;second.httpPort=38081;
        QVERIFY(!repository.save(second));
        QVERIFY(repository.lastError().contains(QStringLiteral("Instance API port overlaps")));
        Instance third;third.name=QStringLiteral("HTTP overlaps first API");third.socksPort=20000;third.httpPort=38080;
        QVERIFY(!repository.save(third));
        QVERIFY(repository.lastError().contains(QStringLiteral("Instance API port overlaps")));
        Instance update=first;update.httpPort=38080;
        QVERIFY(!repository.save(update));
        QCOMPARE(repository.all().size(),1);
    }

    void persistsInstanceLogLevelAcrossRepositoryRestart()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("instance-log-level.sqlite"));
        const QUuid id = QUuid::createUuid();
        {
            InstanceRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            Instance instance;
            instance.id = id;
            instance.name = QStringLiteral("Debug logging");
            instance.logLevel = LogLevel::Debug;
            instance.warpEnabled = true;
            QVERIFY2(repository.save(instance), qPrintable(repository.lastError()));
        }
        {
            InstanceRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            const auto restored = repository.find(id);
            QVERIFY(restored.has_value());
            QCOMPARE(restored->logLevel, LogLevel::Debug);
            QVERIFY(restored->warpEnabled);
        }
    }

    void rejectsOutOfRangeInstanceLogLevel()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        InstanceRepository repository(directory.filePath(QStringLiteral("invalid-log-level.sqlite")));
        QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
        Instance instance;
        instance.name = QStringLiteral("Invalid logging");
        instance.logLevel = static_cast<LogLevel>(99);
        QVERIFY(!repository.save(instance));
        QVERIFY(repository.lastError().contains(QStringLiteral("log level")));
        QVERIFY(repository.all().isEmpty());
    }

    void recordsAppliedSchemaMigrationVersion(){QTemporaryDir d;InstanceRepository repository(d.filePath(QStringLiteral("schema.sqlite")));QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));QCOMPARE(repository.schemaVersion(),7);}
    void upgradesLegacyInstanceSchema(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("legacy.sqlite"));
        const QString connection=QUuid::createUuid().toString(QUuid::WithoutBraces);const QString id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);db.setDatabaseName(path);QVERIFY(db.open());QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE instances(id TEXT PRIMARY KEY,name TEXT NOT NULL,core_type INTEGER NOT NULL DEFAULT 0,socks_port INTEGER NOT NULL,http_port INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 0,profile_id TEXT NULL,server_id TEXT NULL,chain_json TEXT NOT NULL DEFAULT '[]',auto_start INTEGER NOT NULL DEFAULT 0,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)")));
            q.prepare(QStringLiteral("INSERT INTO instances(id,name,socks_port,http_port) VALUES(:id,'Legacy',10808,10809)"));q.bindValue(QStringLiteral(":id"),id);QVERIFY(q.exec());db.close();
        }
        QSqlDatabase::removeDatabase(connection);
        InstanceRepository repository(path);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));QCOMPARE(repository.schemaVersion(),7);
        const auto migrated=repository.find(QUuid(id));QVERIFY(migrated.has_value());QCOMPARE(migrated->name,QStringLiteral("Legacy"));QCOMPARE(migrated->logLevel,LogLevel::Info);
        QVERIFY(migrated->dnsJson.contains(QStringLiteral("1.1.1.1")));QCOMPARE(migrated->routingRulesJson,QStringLiteral("[]"));QVERIFY(!migrated->warpEnabled);
    }
    void allowsMultipleInstancesPerProfile(){
        QTemporaryDir d;InstanceRepository repository(d.filePath(QStringLiteral("multi-instance-per-profile.sqlite")));QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        const QUuid profileId=QUuid::createUuid();
        Instance first;first.name=QStringLiteral("First Instance");first.profileId=profileId;first.socksPort=10808;first.httpPort=10809;QVERIFY2(repository.save(first),qPrintable(repository.lastError()));
        Instance second;second.name=QStringLiteral("Second Instance");second.profileId=profileId;second.socksPort=10810;second.httpPort=10811;QVERIFY2(repository.save(second),qPrintable(repository.lastError()));
        Instance third;third.name=QStringLiteral("Third Instance");third.profileId=profileId;third.socksPort=10812;third.httpPort=10813;QVERIFY2(repository.save(third),qPrintable(repository.lastError()));
        QCOMPARE(repository.all().size(),3);
        // All three should have the same profileId
        for(const auto& instance: repository.all()){
            QCOMPARE(instance.profileId, profileId);
        }
    }
    void migratesLegacyInstancesPreservingProfileAssignments(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("legacy-profile-assignments.sqlite"));
        const QString connection=QUuid::createUuid().toString(QUuid::WithoutBraces);const QString profileId=QUuid::createUuid().toString(QUuid::WithoutBraces);
        const QString firstId=QUuid::createUuid().toString(QUuid::WithoutBraces),secondId=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);db.setDatabaseName(path);QVERIFY(db.open());QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE instances(id TEXT PRIMARY KEY NOT NULL,name TEXT NOT NULL COLLATE NOCASE UNIQUE,core_type INTEGER NOT NULL DEFAULT 0,socks_port INTEGER NOT NULL,http_port INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 0,profile_id TEXT NULL,server_id TEXT NULL,chain_json TEXT NOT NULL DEFAULT '[]',auto_start INTEGER NOT NULL DEFAULT 0,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,CHECK(socks_port BETWEEN 1 AND 45535),CHECK(http_port BETWEEN 1 AND 65535),CHECK(socks_port <> http_port))")));
            q.prepare(QStringLiteral("INSERT INTO instances(id,name,socks_port,http_port,profile_id,server_id,chain_json) VALUES(:id,:name,:socks,:http,:profile,:server,:chain)"));
            q.bindValue(QStringLiteral(":id"),firstId);q.bindValue(QStringLiteral(":name"),QStringLiteral("First legacy"));q.bindValue(QStringLiteral(":socks"),10808);q.bindValue(QStringLiteral(":http"),10809);q.bindValue(QStringLiteral(":profile"),profileId);q.bindValue(QStringLiteral(":server"),QUuid::createUuid().toString());q.bindValue(QStringLiteral(":chain"),QStringLiteral("[]"));QVERIFY(q.exec());
            q.bindValue(QStringLiteral(":id"),secondId);q.bindValue(QStringLiteral(":name"),QStringLiteral("Second legacy"));q.bindValue(QStringLiteral(":socks"),10810);q.bindValue(QStringLiteral(":http"),10811);q.bindValue(QStringLiteral(":profile"),profileId);q.bindValue(QStringLiteral(":server"),QUuid::createUuid().toString());q.bindValue(QStringLiteral(":chain"),QStringLiteral("[\"%1\"]").arg(QUuid::createUuid().toString()));QVERIFY(q.exec());
            db.close();db=QSqlDatabase();
        }
        QSqlDatabase::removeDatabase(connection);
        InstanceRepository repository(path);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
        // Schema version 7 also persists the per-Instance WARP routing switch.
        QCOMPARE(repository.schemaVersion(),7);
        QCOMPARE(repository.all().size(),2);
        // Both instances should retain their profile assignments
        for(const auto& instance:repository.all()){
            QCOMPARE(instance.profileId, QUuid(profileId));
            QVERIFY(!instance.serverId.isNull());
        }
    }
    void rollsBackPartialSchemaUpgrade(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("broken-legacy.sqlite"));
        const QString connection=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);db.setDatabaseName(path);QVERIFY(db.open());
            QSqlQuery q(db);QVERIFY(q.exec(QStringLiteral("CREATE TABLE instances(id TEXT PRIMARY KEY,name TEXT NOT NULL)")));
            db.close();db=QSqlDatabase();
        }
        QSqlDatabase::removeDatabase(connection);
        {InstanceRepository repository(path);QVERIFY(repository.isOpen());QVERIFY(!repository.lastError().isEmpty());QCOMPARE(repository.schemaVersion(),0);}
        const QString verifyConnection=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),verifyConnection);db.setDatabaseName(path);QVERIFY(db.open());
            QSqlQuery q(db);QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='instance_schema_migrations'")));QVERIFY(!q.next());
            QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='app_settings'")));QVERIFY(!q.next());
            db.close();db=QSqlDatabase();
        }
        QSqlDatabase::removeDatabase(verifyConnection);
    }
    void sharedDatabaseKeepsIndependentMigrationHistories(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        DatabaseConnection connection(directory.filePath(QStringLiteral("shared.sqlite")));QVERIFY2(connection.isOpen(),qPrintable(connection.lastError()));
        InstanceRepository instances(connection.database());QVERIFY2(instances.isOpen(),qPrintable(instances.lastError()));
        ProfileRepository profiles(connection.database());installProfileRepositoryTestKey(profiles);QVERIFY2(profiles.isOpen(),qPrintable(profiles.lastError()));
        QCOMPARE(instances.schemaVersion(),7);QCOMPARE(profiles.schemaVersion(),7);
        QSqlQuery query(connection.database());
        QVERIFY(query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name IN ('instance_schema_migrations','profile_schema_migrations') ORDER BY name")));
        QStringList tables;while(query.next())tables.append(query.value(0).toString());
        QCOMPARE(tables,QStringList({QStringLiteral("instance_schema_migrations"),QStringLiteral("profile_schema_migrations")}));
        Profile profile;profile.name=QStringLiteral("Shared database Profile");QVERIFY(profiles.saveProfile(profile));
        Instance instance;instance.name=QStringLiteral("Shared database Instance");instance.profileId=profile.id;QVERIFY(instances.save(instance));
        QCOMPARE(profiles.profiles().size(),1);QCOMPARE(instances.all().size(),1);
    }
    void validatesProfileAndServerOwnershipInSharedDatabase(){
        QTemporaryDir directory;QVERIFY(directory.isValid());
        DatabaseConnection connection(directory.filePath(QStringLiteral("ownership.sqlite")));QVERIFY2(connection.isOpen(),qPrintable(connection.lastError()));
        InstanceRepository instances(connection.database());QVERIFY2(instances.isOpen(),qPrintable(instances.lastError()));
        ProfileRepository profiles(connection.database());installProfileRepositoryTestKey(profiles);QVERIFY2(profiles.isOpen(),qPrintable(profiles.lastError()));
        Profile first;first.name=QStringLiteral("First Profile");QVERIFY(profiles.saveProfile(first));
        Profile second;second.name=QStringLiteral("Second Profile");QVERIFY(profiles.saveProfile(second));
        Server node;node.profileId=first.id;node.name=QStringLiteral("First node");node.protocol=QStringLiteral("vless");node.address=QStringLiteral("one.example.net");node.port=443;QVERIFY(profiles.saveServer(node));
        Instance invalidProfile;invalidProfile.name=QStringLiteral("Invalid Profile reference");invalidProfile.profileId=QUuid::createUuid();
        QVERIFY(!instances.save(invalidProfile));QVERIFY(instances.lastError().contains(QStringLiteral("Profile does not exist")));
        Instance invalidServer;invalidServer.name=QStringLiteral("Cross Profile server");invalidServer.profileId=second.id;invalidServer.serverId=node.id;
        QVERIFY(!instances.save(invalidServer));QVERIFY(instances.lastError().contains(QStringLiteral("does not belong")));
        Instance valid;valid.name=QStringLiteral("Valid assignment");valid.profileId=first.id;valid.serverId=node.id;
        QVERIFY2(instances.save(valid),qPrintable(instances.lastError()));
        const auto loaded=instances.find(valid.id);QVERIFY(loaded.has_value());QCOMPARE(loaded->profileId,first.id);QCOMPARE(loaded->serverId,node.id);

        Server disabled=node;disabled.id=QUuid::createUuid();disabled.name=QStringLiteral("Disabled node");disabled.enabled=false;
        QVERIFY2(profiles.saveServer(disabled),qPrintable(profiles.lastError()));
        Instance disabledAssignment;disabledAssignment.name=QStringLiteral("Disabled assignment");disabledAssignment.profileId=first.id;disabledAssignment.serverId=disabled.id;
        QVERIFY(!instances.save(disabledAssignment));
        QVERIFY(instances.lastError().contains(QStringLiteral("Server is disabled")));

        Instance profilelessAssignment;profilelessAssignment.name=QStringLiteral("Profile-less assignment");profilelessAssignment.serverId=node.id;
        QVERIFY(!instances.save(profilelessAssignment));
        QVERIFY(instances.lastError().contains(QStringLiteral("without a Profile")));
    }
    void rejectsDuplicateName(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance a;a.name=QStringLiteral("Office");Instance b;b.name=QStringLiteral("office");QVERIFY(r.save(a));QVERIFY(!r.save(b));}
    void rejectsPortCollisionAcrossSocksAndHttp(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance a;a.name=QStringLiteral("One");Instance b;b.name=QStringLiteral("Two");b.socksPort=a.httpPort;b.httpPort=13000;QVERIFY(r.save(a));QVERIFY(!r.save(b));}
    void restoresLastActiveInstanceAndPreferencesAfterRestart(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("restart.sqlite"));QUuid id;
        {
            InstanceRepository repository(path);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            Instance instance;instance.name=QStringLiteral("Restart target");instance.autoStart=true;id=instance.id;
            QVERIFY(repository.save(instance));QVERIFY(repository.setSetting(QStringLiteral("last_active_instance"),id.toString(QUuid::WithoutBraces)));
            QVERIFY(repository.setSetting(QStringLiteral("window/maximized"),QStringLiteral("true")));
        }
        {
            InstanceRepository repository(path);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            QCOMPARE(repository.setting(QStringLiteral("last_active_instance")),id.toString(QUuid::WithoutBraces));
            QCOMPARE(repository.setting(QStringLiteral("window/maximized")),QStringLiteral("true"));
            const auto restored=repository.find(id);QVERIFY(restored.has_value());QVERIFY(restored->autoStart);
        }
    }
    void persistsSettingsAndResetsStaleRuntimeState(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance x;x.name=QStringLiteral("Runtime");x.state=InstanceState::Running;QVERIFY(r.save(x));QVERIFY(r.setSetting(QStringLiteral("last_active_instance"),x.id.toString()));QCOMPARE(r.setting(QStringLiteral("last_active_instance")),x.id.toString());QVERIFY(r.resetTransientStates());const auto loaded=r.find(x.id);QVERIFY(loaded.has_value());QCOMPARE(loaded->state,InstanceState::Stopped);}
    void deletesExistingInstance(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance x;x.name=QStringLiteral("Temporary");QVERIFY(r.save(x));QVERIFY(r.remove(x.id));QVERIFY(!r.find(x.id).has_value());QVERIFY(!r.remove(x.id));}
    void createsConsistentBackupSnapshot(){QTemporaryDir d;QVERIFY(d.isValid());const QString source=d.filePath(QStringLiteral("source.sqlite"));const QString backup=d.filePath(QStringLiteral("backup.sqlite"));QUuid id;{InstanceRepository r(source);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));Instance x;x.name=QStringLiteral("Backup Target");id=x.id;QVERIFY2(r.save(x),qPrintable(r.lastError()));QVERIFY2(r.backupTo(backup),qPrintable(r.lastError()));QVERIFY(QFileInfo::exists(backup));}{InstanceRepository restored(backup);QVERIFY2(restored.isOpen(),qPrintable(restored.lastError()));const auto item=restored.find(id);QVERIFY(item.has_value());QCOMPARE(item->name,QStringLiteral("Backup Target"));}}
};
QTEST_GUILESS_MAIN(InstanceRepositoryTests)
#include "test_instance_repository.moc"
