#include "infrastructure/instance_repository.h"
#include <QTemporaryDir>
#include <QTest>
#include <QFileInfo>
using namespace coredeck;
class InstanceRepositoryTests final:public QObject{
    Q_OBJECT
private slots:
    void createsDatabaseAndPersistsInstance(){QTemporaryDir d;QVERIFY(d.isValid());const QString path=d.filePath(QStringLiteral("coredeck.sqlite"));QUuid id,profileId,serverId;QList<QUuid> chainIds;bool autoStart=false;{
        InstanceRepository r(path);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));Instance x;x.name=QStringLiteral("Default");x.socksPort=12080;x.httpPort=12081;x.profileId=profileId=QUuid::createUuid();x.serverId=serverId=QUuid::createUuid();chainIds={QUuid::createUuid(),QUuid::createUuid()};x.chainServerIds=chainIds;x.autoStart=autoStart=true;id=x.id;QVERIFY2(r.save(x),qPrintable(r.lastError()));QCOMPARE(r.all().size(),1);const auto loaded=r.find(id);QVERIFY(loaded.has_value());QCOMPARE(loaded->name,QStringLiteral("Default"));QCOMPARE(loaded->coreType,CoreType::Xray);QCOMPARE(loaded->profileId,profileId);QCOMPARE(loaded->serverId,serverId);}
        {InstanceRepository r(path);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));const auto loaded=r.find(id);QVERIFY(loaded.has_value());QCOMPARE(loaded->socksPort,quint16(12080));QCOMPARE(loaded->httpPort,quint16(12081));QCOMPARE(loaded->profileId,profileId);QCOMPARE(loaded->serverId,serverId);QCOMPARE(loaded->chainServerIds,chainIds);QCOMPARE(loaded->autoStart,autoStart);QCOMPARE(loaded->dnsJson,QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})"));QCOMPARE(loaded->routingRulesJson,QStringLiteral("[]"));}}
    void rejectsDuplicateName(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance a;a.name=QStringLiteral("Office");Instance b;b.name=QStringLiteral("office");QVERIFY(r.save(a));QVERIFY(!r.save(b));}
    void rejectsPortCollisionAcrossSocksAndHttp(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance a;a.name=QStringLiteral("One");Instance b;b.name=QStringLiteral("Two");b.socksPort=a.httpPort;b.httpPort=13000;QVERIFY(r.save(a));QVERIFY(!r.save(b));}
    void persistsSettingsAndResetsStaleRuntimeState(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance x;x.name=QStringLiteral("Runtime");x.state=InstanceState::Running;QVERIFY(r.save(x));QVERIFY(r.setSetting(QStringLiteral("last_active_instance"),x.id.toString()));QCOMPARE(r.setting(QStringLiteral("last_active_instance")),x.id.toString());QVERIFY(r.resetTransientStates());const auto loaded=r.find(x.id);QVERIFY(loaded.has_value());QCOMPARE(loaded->state,InstanceState::Stopped);}
    void deletesExistingInstance(){QTemporaryDir d;InstanceRepository r(d.filePath(QStringLiteral("db.sqlite")));QVERIFY(r.isOpen());Instance x;x.name=QStringLiteral("Temporary");QVERIFY(r.save(x));QVERIFY(r.remove(x.id));QVERIFY(!r.find(x.id).has_value());QVERIFY(!r.remove(x.id));}
    void createsConsistentBackupSnapshot(){QTemporaryDir d;QVERIFY(d.isValid());const QString source=d.filePath(QStringLiteral("source.sqlite"));const QString backup=d.filePath(QStringLiteral("backup.sqlite"));QUuid id;{InstanceRepository r(source);QVERIFY2(r.isOpen(),qPrintable(r.lastError()));Instance x;x.name=QStringLiteral("Backup Target");id=x.id;QVERIFY2(r.save(x),qPrintable(r.lastError()));QVERIFY2(r.backupTo(backup),qPrintable(r.lastError()));QVERIFY(QFileInfo::exists(backup));}{InstanceRepository restored(backup);QVERIFY2(restored.isOpen(),qPrintable(restored.lastError()));const auto item=restored.find(id);QVERIFY(item.has_value());QCOMPARE(item->name,QStringLiteral("Backup Target"));}}
};
QTEST_GUILESS_MAIN(InstanceRepositoryTests)
#include "test_instance_repository.moc"
