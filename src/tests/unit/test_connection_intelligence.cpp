#include "application/connection_intelligence.h"

#include <QtTest>
#include <QRegularExpression>

using namespace coredeck;

class ConnectionIntelligenceTests final : public QObject {
    Q_OBJECT

private slots:
    void ranksOnlyRecentSuccessfulEndToEndTunnels()
    {
        const QDateTime now = QDateTime::fromString(QStringLiteral("2026-12-19T15:00:00.000Z"), Qt::ISODateWithMs);
        Server slower; slower.id = QUuid::createUuid(); slower.name = QStringLiteral("High throughput");
        slower.enabled = true; slower.realTestStatus = QStringLiteral("success"); slower.realLatencyMs = 90;
        slower.realTestedAtUtc = QStringLiteral("2026-12-19T14:58:00.000Z");
        slower.speedTestStatus = QStringLiteral("success"); slower.downloadSpeedMbps = 100.0;
        slower.speedTestedAtUtc = QStringLiteral("2026-12-19T14:58:00.000Z");

        Server lowerLatency; lowerLatency.id = QUuid::createUuid(); lowerLatency.name = QStringLiteral("Low latency");
        lowerLatency.enabled = true; lowerLatency.realTestStatus = QStringLiteral("success"); lowerLatency.realLatencyMs = 40;
        lowerLatency.realTestedAtUtc = QStringLiteral("2026-12-19T14:59:00.000Z");
        lowerLatency.speedTestStatus = QStringLiteral("success"); lowerLatency.downloadSpeedMbps = 10.0;
        lowerLatency.speedTestedAtUtc = QStringLiteral("2026-12-19T14:59:00.000Z");

        Server failed; failed.id = QUuid::createUuid(); failed.enabled = true;
        failed.realTestStatus = QStringLiteral("failed"); failed.realLatencyMs = 1;
        failed.realTestedAtUtc = QStringLiteral("2026-12-19T14:59:00.000Z");

        Server stale; stale.id = QUuid::createUuid(); stale.enabled = true;
        stale.realTestStatus = QStringLiteral("success"); stale.realLatencyMs = 1;
        stale.realTestedAtUtc = QStringLiteral("2026-12-19T12:00:00.000Z");

        Server disabled = lowerLatency; disabled.id = QUuid::createUuid(); disabled.enabled = false;

        const auto ranked = ConnectionIntelligence::rankServers(
            {slower, lowerLatency, failed, stale, disabled}, now, 60);
        QCOMPARE(ranked.size(), 2);
        QCOMPARE(ranked.first().server.id, slower.id);
        QVERIFY(ranked.first().score > ranked.last().score);
        QVERIFY(ranked.first().explanation.contains(QStringLiteral("Verified tunnel")));
        QVERIFY(ranked.first().explanation.contains(QStringLiteral("100.0 Mbps")));
    }

    void prefersReliableTunnelsAndIgnoresPendingProbeRows()
    {
        const QDateTime now = QDateTime::fromString(QStringLiteral("2026-12-19T15:00:00.000Z"), Qt::ISODateWithMs);
        Server stable; stable.id = QUuid::createUuid(); stable.name = QStringLiteral("Stable");
        stable.enabled = true; stable.realTestStatus = QStringLiteral("success");
        stable.realLatencyMs = 80; stable.realTestedAtUtc = QStringLiteral("2026-12-19T14:59:00.000Z");
        Server unstable = stable; unstable.id = QUuid::createUuid(); unstable.name = QStringLiteral("Unstable");
        QHash<QUuid, QList<ServerTestHistory>> history;
        for (int i = 0; i < 5; ++i) {
            ServerTestHistory sample;
            sample.serverId = stable.id;
            sample.mode = QStringLiteral("real");
            sample.status = QStringLiteral("success");
            sample.metric = 80 + i * 2;
            sample.testedAtUtc = QStringLiteral("2026-12-19T14:5%1:00.000Z").arg(i);
            history[stable.id].append(sample);
        }
        for (int i = 0; i < 5; ++i) {
            ServerTestHistory sample;
            sample.serverId = unstable.id;
            sample.mode = QStringLiteral("real");
            sample.status = i < 2 ? QStringLiteral("success") : QStringLiteral("failed");
            sample.metric = i < 2 ? 80 + i * 3 : -1.0;
            sample.result = i == 4 ? QStringLiteral("Auto Select probe pending.") : QStringLiteral("probe");
            sample.testedAtUtc = QStringLiteral("2026-12-19T14:5%1:00.000Z").arg(i);
            history[unstable.id].append(sample);
        }

        const auto ranked = ConnectionIntelligence::rankServers({stable, unstable}, now, 60, history);
        QCOMPARE(ranked.size(), 2);
        QCOMPARE(ranked.first().server.id, stable.id);
        QVERIFY(ranked.first().score > ranked.last().score);
        QVERIFY(ranked.last().explanation.contains(QStringLiteral("reliability")));
    }

    void networkFingerprintIsHashedAndStableDuringAProbeWindow()
    {
        const QString first = ConnectionIntelligence::networkFingerprint();
        if (first.isEmpty()) QSKIP("No active non-loopback network interface is available.");
        QCOMPARE(first.size(), 64);
        QVERIFY(QRegularExpression(QStringLiteral("^[0-9a-f]{64}$")).match(first).hasMatch());
        const QString second = ConnectionIntelligence::networkFingerprint();
        QCOMPARE(second, first);
    }

    void excludesInvalidAndFutureTimestamps()
    {
        const QDateTime now = QDateTime::fromString(QStringLiteral("2026-12-19T15:00:00Z"), Qt::ISODate);
        Server invalid; invalid.id = QUuid::createUuid(); invalid.enabled = true;
        invalid.realTestStatus = QStringLiteral("success"); invalid.realLatencyMs = 10;
        invalid.realTestedAtUtc = QStringLiteral("not-a-date");
        Server future = invalid; future.id = QUuid::createUuid();
        future.realTestedAtUtc = QStringLiteral("2026-12-19T16:00:00Z");
        QCOMPARE(ConnectionIntelligence::rankServers({invalid, future}, now).size(), 0);
    }
};

QTEST_GUILESS_MAIN(ConnectionIntelligenceTests)
#include "test_connection_intelligence.moc"
