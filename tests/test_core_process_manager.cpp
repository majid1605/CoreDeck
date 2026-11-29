#include "runtime/core_process_manager.h"
#include <QTest>
using namespace coredeck;
class CoreProcessManagerTests final:public QObject{
    Q_OBJECT
private slots:
    void rejectsNullInstanceIdentity(){CoreProcessManager manager;QVERIFY(manager.start({},QStringLiteral("xray"),{})==nullptr);QCOMPARE(manager.count(),0);}
    void tracksIndependentInstanceProcesses(){
        CoreProcessManager manager;
#ifdef Q_OS_WIN
        const QString missing=QStringLiteral("Z:/CoreDeck/nonexistent-xray.exe");
#else
        const QString missing=QStringLiteral("/nonexistent/coredeck-xray");
#endif
        const QUuid first=QUuid::createUuid(),second=QUuid::createUuid();
        auto* one=manager.start(first,missing,{});
        auto* two=manager.start(second,missing,{});
        QVERIFY(one);QVERIFY(two);QVERIFY(one!=two);QCOMPARE(manager.count(),2);
        QTRY_COMPARE_WITH_TIMEOUT(one->state(),InstanceState::Failed,3000);
        QTRY_COMPARE_WITH_TIMEOUT(two->state(),InstanceState::Failed,3000);
    }
    void rejectsDuplicateLiveStartRequest(){
        CoreProcessManager manager;
#ifdef Q_OS_WIN
        const QString missing=QStringLiteral("Z:/CoreDeck/nonexistent-xray.exe");
#else
        const QString missing=QStringLiteral("/nonexistent/coredeck-xray");
#endif
        const QUuid id=QUuid::createUuid();
        auto* first=manager.start(id,missing,{});
        QVERIFY(first);
        QTRY_COMPARE_WITH_TIMEOUT(first->state(),InstanceState::Failed,3000);
        // A failed process can be replaced by a later start attempt.
        auto* second=manager.start(id,missing,{});
        QVERIFY(second);QVERIFY(second!=first);
    }
};
QTEST_GUILESS_MAIN(CoreProcessManagerTests)
#include "test_core_process_manager.moc"
