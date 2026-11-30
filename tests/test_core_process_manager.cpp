#include "runtime/core_process_manager.h"
#include <QTest>
#include <QSignalSpy>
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
        auto* one=manager.start(first,missing,{});auto* two=manager.start(second,missing,{});
        QVERIFY(one);QVERIFY(two);QVERIFY(one!=two);QCOMPARE(manager.count(),2);
        QTRY_COMPARE_WITH_TIMEOUT(one->state(),InstanceState::Failed,3000);
        QTRY_COMPARE_WITH_TIMEOUT(two->state(),InstanceState::Failed,3000);
    }
    void failedStartEmitsTerminalLifecycleSignal(){
#ifdef Q_OS_WIN
        const QString missing=QStringLiteral("Z:/CoreDeck/nonexistent-xray.exe");
#else
        const QString missing=QStringLiteral("/nonexistent/coredeck-xray");
#endif
        CoreProcessManager manager;const QUuid id=QUuid::createUuid();
        auto* process=manager.start(id,missing,{});
        QVERIFY(process);
        QSignalSpy finishedSpy(process,&CoreProcess::finished);
        QTRY_COMPARE_WITH_TIMEOUT(process->state(),InstanceState::Failed,3000);
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(),1,3000);
        const auto arguments=finishedSpy.takeFirst();
        QCOMPARE(arguments.at(0).toInt(),-1);
        QCOMPARE(arguments.at(1).value<QProcess::ExitStatus>(),QProcess::CrashExit);
    }
    void rejectsDuplicateLiveStartRequest(){
#ifdef Q_OS_WIN
        const QString missing=QStringLiteral("Z:/CoreDeck/nonexistent-xray.exe");
#else
        const QString missing=QStringLiteral("/nonexistent/coredeck-xray");
#endif
        CoreProcessManager manager;const QUuid id=QUuid::createUuid();auto* first=manager.start(id,missing,{});
        QVERIFY(first);QTRY_COMPARE_WITH_TIMEOUT(first->state(),InstanceState::Failed,3000);
        auto* second=manager.start(id,missing,{});QVERIFY(second);QVERIFY(second!=first);
    }
    void userStopIsNotReportedAsCrash(){
        const QString fixture=qEnvironmentVariable("COREDECK_PROCESS_FIXTURE");
        QVERIFY2(!fixture.isEmpty(),"Process fixture path was not provided by CTest.");
        CoreProcessManager manager;const QUuid id=QUuid::createUuid();auto* process=manager.start(id,fixture,{});
        QVERIFY(process);QTRY_COMPARE_WITH_TIMEOUT(process->state(),InstanceState::Running,3000);
        QVERIFY(manager.stop(id,100));QTRY_COMPARE_WITH_TIMEOUT(process->state(),InstanceState::Stopped,5000);
    }
};
QTEST_GUILESS_MAIN(CoreProcessManagerTests)
#include "test_core_process_manager.moc"
