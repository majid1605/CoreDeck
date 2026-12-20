#include "runtime/warp_endpoint_scanner.h"
#include <QSignalSpy>
#include <QTcpServer>
#include <QtTest>
using namespace coredeck;
class WarpEndpointScannerTests final : public QObject {
    Q_OBJECT
private slots:
    void scansReachableEndpointAndRejectsHostnames()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        WarpEndpointScanner scanner;
        QSignalSpy finished(&scanner, &WarpEndpointScanner::scanFinished);
        const QString endpoint = QStringLiteral("127.0.0.1:%1").arg(server.serverPort());
        scanner.scan({endpoint, QStringLiteral("example.com:443"), endpoint}, 443, 500);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        const QVariantList results = finished.takeFirst().at(0).toList();
        QCOMPARE(results.size(), 2);
        QVERIFY(results.at(0).toMap().value(QStringLiteral("reachable")).toBool());
        QVERIFY(!results.at(0).toMap().value(QStringLiteral("usable")).toBool()); // Loopback cannot be saved as a WARP endpoint.
        QCOMPARE(results.at(0).toMap().value(QStringLiteral("host")).toString(), QStringLiteral("127.0.0.1"));
        QVERIFY(results.at(0).toMap().value(QStringLiteral("latencyMs")).toLongLong() >= 0);
        QVERIFY(!results.at(1).toMap().value(QStringLiteral("reachable")).toBool());
        QVERIFY(results.at(1).toMap().value(QStringLiteral("message")).toString().contains(QStringLiteral("hostnames")));
    }
    void rejectsMalformedAndOutOfRangeEndpoints()
    {
        WarpEndpointScanner scanner;
        QSignalSpy finished(&scanner, &WarpEndpointScanner::scanFinished);
        scanner.scan({QStringLiteral("not-an-ip"), QStringLiteral("192.0.2.1:70000"), QStringLiteral("[2001:db8::zz]:443")});
        QCOMPARE(finished.count(), 1);
        const QVariantList results = finished.takeFirst().at(0).toList();
        QCOMPARE(results.size(), 3);
        for (const QVariant& result : results) QVERIFY(!result.toMap().value(QStringLiteral("reachable")).toBool());
    }
    void cancellationStopsCurrentProbe()
    {
        WarpEndpointScanner scanner;
        QSignalSpy finished(&scanner, &WarpEndpointScanner::scanFinished);
        scanner.scan({QStringLiteral("192.0.2.1:443"), QStringLiteral("192.0.2.2:443")}, 443, 5000);
        QVERIFY(scanner.isBusy());
        scanner.cancel();
        QVERIFY(!scanner.isBusy());
        QCOMPARE(finished.count(), 1);
        const QVariantList results = finished.takeFirst().at(0).toList();
        QVERIFY(results.last().toMap().value(QStringLiteral("message")).toString().contains(QStringLiteral("cancelled")));
        QVERIFY(results.first().toMap().value(QStringLiteral("message")).toString().contains(QStringLiteral("Cancelled")));
    }
};
QTEST_GUILESS_MAIN(WarpEndpointScannerTests)
#include "test_warp_endpoint_scanner.moc"
