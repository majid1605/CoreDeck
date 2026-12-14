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

    void reportsFrontedSnowflakeProbeTargetInsteadOfPlaceholder() {
        TorBridgeScanner scanner;
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({QStringLiteral("snowflake 192.0.2.3:80 FINGERPRINT url=https://broker.example/ fronts=127.0.0.1,cdn.example")});
        QCOMPARE(resultSpy.size(), 1);
        QCOMPARE(finishedSpy.size(), 1);
        const QVariantMap result = resultSpy.at(0).at(0).toMap();
        QCOMPARE(result.value(QStringLiteral("transport")).toString(), QStringLiteral("snowflake"));
        QCOMPARE(result.value(QStringLiteral("host")).toString(), QStringLiteral("127.0.0.1"));
        QCOMPARE(result.value(QStringLiteral("port")).toUInt(), 443U);
        QVERIFY(result.value(QStringLiteral("tested")).toBool());
    }

    void parsesCommaSeparatedFrontAsSingleProbeHost() {
        TorBridgeScanner scanner;
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({QStringLiteral("meek_lite 192.0.2.20:80 FINGERPRINT url=https://broker.example/ front=127.0.0.1,cdn.example")});
        QCOMPARE(resultSpy.size(), 1);
        QCOMPARE(finishedSpy.size(), 1);
        const QVariantMap result = resultSpy.at(0).at(0).toMap();
        QCOMPARE(result.value(QStringLiteral("transport")).toString(), QStringLiteral("meek_lite"));
        QCOMPARE(result.value(QStringLiteral("host")).toString(), QStringLiteral("127.0.0.1"));
        QCOMPARE(result.value(QStringLiteral("port")).toUInt(), 443U);
    }

    void prefersSnowflakeSqsQueueWhenNoFrontIsConfigured() {
        TorBridgeScanner scanner;
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({QStringLiteral("snowflake 192.0.2.3:80 FINGERPRINT sqsqueue=https://127.0.0.1/broker url=https://fallback.example/")});
        QCOMPARE(resultSpy.size(), 1);
        QCOMPARE(finishedSpy.size(), 1);
        const QVariantMap result = resultSpy.at(0).at(0).toMap();
        QCOMPARE(result.value(QStringLiteral("transport")).toString(), QStringLiteral("snowflake"));
        QCOMPARE(result.value(QStringLiteral("host")).toString(), QStringLiteral("127.0.0.1"));
        QCOMPARE(result.value(QStringLiteral("port")).toUInt(), 443U);
    }

    void parsesDnsttDnsOverTlsResolverAsProbeTarget() {
        TorBridgeScanner scanner;
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({QStringLiteral("dnstt 192.0.2.4:1 FINGERPRINT dot=127.0.0.1:853 pubkey=abc domain=example.org")});
        QCOMPARE(resultSpy.size(), 1);
        QCOMPARE(finishedSpy.size(), 1);
        const QVariantMap result = resultSpy.at(0).at(0).toMap();
        QCOMPARE(result.value(QStringLiteral("transport")).toString(), QStringLiteral("dnstt"));
        QCOMPARE(result.value(QStringLiteral("host")).toString(), QStringLiteral("127.0.0.1"));
        QCOMPARE(result.value(QStringLiteral("port")).toUInt(), 853U);
        QVERIFY(result.value(QStringLiteral("tested")).toBool());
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
