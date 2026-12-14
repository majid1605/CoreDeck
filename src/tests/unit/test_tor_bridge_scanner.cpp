#include "runtime/tor_bridge_scanner.h"

#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QSslSocket>
#include <QElapsedTimer>
#include <QTimer>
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

    void runsBoundedParallelProbesWithoutBlockingTheCaller() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        connect(&server, &QTcpServer::newConnection, &server, [&server] {
            while (server.hasPendingConnections()) {
                QTcpSocket* socket = server.nextPendingConnection();
                QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
        QStringList lines;
        for (int i = 0; i < 28; ++i)
            lines.append(QStringLiteral("obfs4 127.0.0.1:%1 %2 cert=abc").arg(server.serverPort())
                .arg(QString::number(i).rightJustified(40, QLatin1Char('0'))));
        TorBridgeScanner scanner(nullptr, true, 1200);
        QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        QElapsedTimer elapsed; elapsed.start();
        scanner.scan(lines);
        QVERIFY2(elapsed.elapsed() < 500, "scan() must schedule asynchronous probes, not block the caller");
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.size(), 1, 5000);
        QCOMPARE(resultSpy.size(), lines.size());
        QCOMPARE(scanner.peakConcurrentProbes(), 20);
        QVERIFY(scanner.peakConcurrentProbes() <= 20);
    }

    void probesFrontedTransportsWithTlsAndCancelsWebTunnelHandshakes() {
        if (!QSslSocket::supportsSsl())
            QSKIP("The active Qt platform has no TLS backend; TLS probe checks run on TLS-enabled builds.");
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QList<QTcpSocket*> accepted;
        connect(&server, &QTcpServer::newConnection, &server, [&server, &accepted] {
            while (server.hasPendingConnections()) accepted.append(server.nextPendingConnection());
        });
        const QString line = QStringLiteral("webtunnel 127.0.0.1:%1 FINGERPRINT url=https://127.0.0.1:%1/tunnel").arg(server.serverPort());
        const QString frontLine = QStringLiteral("meek_lite 192.0.2.1:80 FINGERPRINT url=https://127.0.0.1:%1/")
            .arg(server.serverPort());
        {
            TorBridgeScanner scanner(nullptr, true, 120);
            QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
            QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
            scanner.scan({frontLine});
            QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.size(), 1, 2000);
            QCOMPARE(resultSpy.size(), 1);
            QCOMPARE(resultSpy.first().first().toMap().value(QStringLiteral("testMethod")).toString(), QStringLiteral("Front TLS"));
            QVERIFY(!resultSpy.first().first().toMap().value(QStringLiteral("reachable")).toBool());
            QVERIFY(!resultSpy.first().first().toMap().value(QStringLiteral("status")).toString().isEmpty());
        }
        {
            TorBridgeScanner scanner(nullptr, true, 120);
            QSignalSpy resultSpy(&scanner, &TorBridgeScanner::bridgeResult);
            QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
            scanner.scan({line});
            QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.size(), 1, 2000);
            QCOMPARE(resultSpy.size(), 1);
            QVERIFY(!resultSpy.first().first().toMap().value(QStringLiteral("reachable")).toBool());
            QVERIFY(resultSpy.first().first().toMap().value(QStringLiteral("status")).toString().contains("timed out", Qt::CaseInsensitive));
        }
        {
            TorBridgeScanner scanner(nullptr, true, 5000);
            QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
            scanner.scan({line});
            QVERIFY(scanner.isScanning());
            scanner.cancel();
            QCOMPARE(finishedSpy.size(), 1);
            QVERIFY(finishedSpy.first().at(2).toBool());
            QVERIFY(!scanner.isScanning());
        }
        qDeleteAll(accepted);
    }

    void replacingAnActiveScanDoesNotEmitAStaleCancelledCompletion() {
        if (!QSslSocket::supportsSsl())
            QSKIP("The active Qt platform has no TLS backend; replacement of TLS probes is covered on TLS-enabled builds.");
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const QString line = QStringLiteral("webtunnel 127.0.0.1:%1 FINGERPRINT url=https://127.0.0.1:%1/tunnel")
            .arg(server.serverPort());
        TorBridgeScanner scanner(nullptr, true, 5000);
        QSignalSpy finishedSpy(&scanner, &TorBridgeScanner::finished);
        scanner.scan({line});
        QVERIFY(scanner.isScanning());
        scanner.scan({line});
        QVERIFY(scanner.isScanning());
        QCOMPARE(finishedSpy.size(), 0);
        scanner.cancel();
        QCOMPARE(finishedSpy.size(), 1);
        QVERIFY(finishedSpy.first().at(2).toBool());
    }

    void prioritizesWorkingFixedEndpointsAndDoesNotMisreadFrontLatency() {
        const QString slow = QStringLiteral("obfs4 198.18.0.1:443 FINGERPRINT cert=slow");
        const QString fast = QStringLiteral("webtunnel 198.18.0.2:443 FINGERPRINT url=https://front.example/t");
        const QString fronted = QStringLiteral("snowflake 192.0.2.3:80 FINGERPRINT front=cdn.example");
        const QString untested = QStringLiteral("vanilla 198.18.0.4:443");
        const QString failed = QStringLiteral("obfs4 198.18.0.5:443 FINGERPRINT cert=failed");
        const QVariantList results{
            QVariantMap{{QStringLiteral("line"), slow}, {QStringLiteral("tested"), true}, {QStringLiteral("reachable"), true}, {QStringLiteral("latencyMs"), 80}},
            QVariantMap{{QStringLiteral("line"), fronted}, {QStringLiteral("tested"), true}, {QStringLiteral("reachable"), true}, {QStringLiteral("latencyMs"), 1}},
            QVariantMap{{QStringLiteral("line"), fast}, {QStringLiteral("tested"), true}, {QStringLiteral("reachable"), true}, {QStringLiteral("latencyMs"), 12}},
            QVariantMap{{QStringLiteral("line"), failed}, {QStringLiteral("tested"), true}, {QStringLiteral("reachable"), false}},
            QVariantMap{{QStringLiteral("line"), untested}, {QStringLiteral("tested"), false}}
        };
        const QStringList ordered = TorBridgeScanner::prioritizeForSmartConnect(results,
            {slow, QStringLiteral("vanilla 198.18.0.6:443")});
        QCOMPARE(ordered, QStringList({fast, slow, fronted, untested, failed, QStringLiteral("vanilla 198.18.0.6:443")}));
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

QTEST_GUILESS_MAIN(TorBridgeScannerTest)
#include "test_tor_bridge_scanner.moc"
