#include "infrastructure/instance_repository.h"
#include <QTemporaryDir>
#include <QTest>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
using namespace coredeck;
class InstanceRepositoryTests final:public QObject{
    Q_OBJECT
private slots:
    void createsDatabaseAndPersistsInstance(){QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("coredeck.sqlite"));QUuid id,profileId,serverId;QList<QUuid> chainIds;bool autoStart=false;{
        InstanceRepository r(path);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));Instance x;x.name=QStringLiteral("Default");x.socksPort=12080;x.httpPort=12081;x.profileId=profileId=QUuid::createUuid();x.serverId=serverId=QUuid::createUuid();chainIds={QUuid::createUuid(),QUuid::createUuid()};x.chainServerIds=chainIds;x.autoStart=autoStart=true;id=x.id;QVERIFY2(r.save(x),qPrintable(r.lastError()));QCOMPARE(r.all().size(),1);const auto loaded=r.find(id);QVERIFY(loaded.has_value());QCOMPARE(loaded->name,QStringLiteral("Default"));QCOMPARE(loaded->coreType,CoreType::Xray);QCOMPARE(loaded->profileId,profileId);QCOMPARE(loaded->serverId,serverId);}
        {InstanceRepository r(path);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));const auto loaded=r.find(id);QVERIFY(loaded.has_value());QCOMPARE(loaded->socksPort,quint16(12080));QCOMPARE(loaded->httpPort,quint16(12081));QCOMPARE(loaded->profileId,profileId);QCOMPARE(loaded->serverId,serverId);QCOMPARE(loaded->chainServerIds,chainIds);QCOMPARE(loaded->autoStart,autoStart);QCOMPARE(loaded->dnsJson,QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})"));QCOMPARE(loaded->routingRulesJson,QStringLiteral("[]"));}}
    void recordsAppliedSchemaMigrationVersion(){QTemporaryDir d;InstanceRepository repository(d.filePath(QStringLiteral("schema.sqlite")));QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));QCOMPARE(repository.schemaVersion(),1);}
    void upgradesLegacyInstanceSchema(){
        QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("legacy.sqlite"));
        const QString connection=QUuid::createUuid().toString(QUuid::WithoutBraces);const QString id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);db.setDatabaseName(path);QVERIFY(db.open());QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE instances(id TEXT PRIMARY KEY,name TEXT NOT NULL,core_type INTEGER NOT NULL DEFAULT 0,socks_port INTEGER NOT NULL,http_port INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 0,profile_id TEXT NULL,server_id TEXT NULL,chain_json TEXT NOT NULL DEFAULT '[]',auto_start INTEGER NOT NULL DEFAULT 0,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)")));
            q.prepare(QStringLiteral("INSERT INTO instances(id,name,socks_port,http_port) VALUES(:id,'Legacy',10808,10809)"));q.bindValue(QStringLiteral(":id"),id);QVERIFY(q.exec());db.close();
        }
        QSqlDatabase::removeDatabase(connection);
        InstanceRepository repository(path);QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));QCOMPARE(repository.schemaVersion(),1);
        const auto migrated=repository.find(QUuid(id));QVERIFY(migrated.has_value());QCOMPARE(migrated->name,QStringLiteral("Legacy"));
        QVERIFY(migrated->dnsJson.contains(QStringLiteral("1.1.1.1")));QCOMPARE(migrated->routingRulesJson,QStringLiteral("[]"));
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
            QSqlQuery q(db);QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='schema_migrations'")));QVERIFY(!q.next());
            QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='app_settings'")));QVERIFY(!q.next());
            db.close();db=QSqlDatabase();
        }
        QSqlDatabase::removeDatabase(verifyConnection);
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
