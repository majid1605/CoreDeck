#include "runtime/tor_bridge_scanner.h"

#include <QSignalSpy>
#include <QtTest>

using namespace coredeck;

class TorBridgeScannerTest final : public QObject {
    Q_OBJECT
private slots:
    void reportsMalformedBridgeLinesWithoutBlocking() {
        TorBridgeScanner scanner;
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({QStringLiteral("not-a-bridge"), QStringLiteral("# comment")});
        QCOMPARE(resultSpy.size(), 2);
        QCOMPARE(finishedSpy.size(), 1);
        QVERIFY(!scanner.isScanning());
        const QVariantMap first = resultSpy.at(0).at(0).toMap();
        QVERIFY(!first.value(QStringLiteral("reachable")).toBool());
        QVERIFY(first.value(QStringLiteral("tested")).toBool());
        QCOMPARE(first.value(QStringLiteral("testMethod")).toString(), QStringLiteral("Parse / validation"));
        QVERIFY(!first.value(QStringLiteral("status")).toString().isEmpty());
    }

    void rejectsLoopbackTargetsInsteadOfProbingThem() {
        TorBridgeScanner scanner;
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({QStringLiteral("obfs4 127.0.0.1:443 FINGERPRINT cert=abc")});
        QCOMPARE(resultSpy.size(), 1);
        QCOMPARE(finishedSpy.size(), 1);
        QVERIFY(!resultSpy.at(0).at(0).toMap().value(QStringLiteral("reachable")).toBool());
    }

    void rejectsDocumentationRangeBridgePlaceholders() {
        TorBridgeScanner scanner;
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({QStringLiteral("obfs4 192.0.2.44:443 FINGERPRINT cert=abc")});
        QCOMPARE(resultSpy.size(), 1);
        QCOMPARE(finishedSpy.size(), 1);
        const QVariantMap result = resultSpy.at(0).at(0).toMap();
        QVERIFY(!result.value(QStringLiteral("reachable")).toBool());
        QCOMPARE(result.value(QStringLiteral("transport")).toString(), QStringLiteral("obfs4"));
        QCOMPARE(result.value(QStringLiteral("host")).toString(), QStringLiteral("192.0.2.44"));
        QCOMPARE(result.value(QStringLiteral("port")).toUInt(), 443U);
        QVERIFY(result.value(QStringLiteral("status")).toString().contains(QStringLiteral("documentation")));
    }
};

QTEST_APPLESS_MAIN(TorBridgeScannerTest)
#include "test_tor_bridge_scanner.moc"
