#include "application/instance_registry.h"
#include <QTest>
using namespace coredeck;
class InstanceRegistryTests final:public QObject{
    Q_OBJECT
private slots:
    void addsValidInstance(){InstanceRegistry r;Instance x;x.name=QStringLiteral("Default");QString error;QVERIFY2(r.add(x,&error),qPrintable(error));QCOMPARE(r.all().size(),1);QCOMPARE(r.all().first().name,QStringLiteral("Default"));}
    void rejectsDuplicateNameCaseInsensitively(){InstanceRegistry r;Instance a;a.name=QStringLiteral("Work");QVERIFY(r.add(a));Instance b;b.name=QStringLiteral("work");QVERIFY(!r.add(b));QCOMPARE(r.all().size(),1);}
    void rejectsOverlappingPorts(){InstanceRegistry r;Instance a;a.name=QStringLiteral("One");QVERIFY(r.add(a));Instance b;b.name=QStringLiteral("Two");b.socksPort=a.httpPort;b.httpPort=static_cast<quint16>(a.httpPort+1);QVERIFY(!r.add(b));}
    void rejectsApiPortOverlappingOwnHttpPort(){InstanceRegistry r;Instance x;x.name=QStringLiteral("Invalid");x.socksPort=10808;x.httpPort=30808;QString error;QVERIFY2(!r.add(x,&error),qPrintable(error));QVERIFY(r.all().isEmpty());}
    void rejectsUpdateApiPortOverlappingOwnHttpPort(){InstanceRegistry r;Instance x;x.name=QStringLiteral("Valid");QVERIFY(r.add(x));x.httpPort=static_cast<quint16>(x.socksPort+20000);QString error;QVERIFY2(!r.update(x,&error),qPrintable(error));const auto* saved=r.find(x.id);QVERIFY(saved);QCOMPARE(saved->httpPort,static_cast<quint16>(10809));}
    void updatesSelectedProfileAndServer(){InstanceRegistry r;Instance x;x.name=QStringLiteral("Work");QVERIFY(r.add(x));x.profileId=QUuid::createUuid();x.serverId=QUuid::createUuid();QString error;QVERIFY2(r.update(x,&error),qPrintable(error));const auto* saved=r.find(x.id);QVERIFY(saved);QCOMPARE(saved->profileId,x.profileId);QCOMPARE(saved->serverId,x.serverId);}
    void refusesToRemoveRunningInstance(){InstanceRegistry r;Instance x;x.name=QStringLiteral("Active");QVERIFY(r.add(x));QVERIFY(r.setState(x.id,InstanceState::Running));QVERIFY(!r.remove(x.id));QCOMPARE(r.all().size(),1);}
    void removesStoppedInstance(){InstanceRegistry r;Instance x;x.name=QStringLiteral("Temporary");QVERIFY(r.add(x));QVERIFY(r.remove(x.id));QVERIFY(r.all().isEmpty());}
};
QTEST_GUILESS_MAIN(InstanceRegistryTests)
#include "test_instance_registry.moc"
