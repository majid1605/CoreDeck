#include "runtime/latency_probe.h"
#include <QTcpServer>
#include <QSignalSpy>
#include <QTest>
#include <memory>
using namespace coredeck;
class LatencyProbeTests final:public QObject{
    Q_OBJECT
private slots:
    void measuresLocalTcpConnection(){
        QTcpServer server;QVERIFY(server.listen(QHostAddress::LocalHost,0));
        LatencyProbe probe;QSignalSpy spy(&probe,&LatencyProbe::finished);QVERIFY(spy.isValid());
        probe.start(QStringLiteral("127.0.0.1"),server.serverPort(),2000);
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(),1,3000);
        const auto args=spy.takeFirst();QVERIFY(args.at(0).toBool());QVERIFY(args.at(1).toLongLong()>=0);
    }
    void runsMultipleTcpProbesConcurrently(){
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost,0));
        QList<std::unique_ptr<LatencyProbe>> probes;
        QList<std::unique_ptr<QSignalSpy>> spies;
        for(int i=0;i<16;++i){
            probes.append(std::make_unique<LatencyProbe>());
            spies.append(std::make_unique<QSignalSpy>(probes.last().get(),&LatencyProbe::finished));
            QVERIFY(spies.last()->isValid());
            probes.last()->start(QStringLiteral("127.0.0.1"),server.serverPort(),2500);
        }
        for(const auto& spy:spies)QTRY_COMPARE_WITH_TIMEOUT(spy->count(),1,3000);
        for(const auto& spy:spies)QVERIFY(spy->takeFirst().at(0).toBool());
    }
    void rejectsEmptyHost(){
        LatencyProbe probe;QSignalSpy spy(&probe,&LatencyProbe::finished);probe.start(QString(),443);
        QCOMPARE(spy.count(),1);QVERIFY(!spy.takeFirst().at(0).toBool());
    }
};
QTEST_GUILESS_MAIN(LatencyProbeTests)
#include "test_latency_probe.moc"
