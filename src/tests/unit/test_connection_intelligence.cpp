#include "application/connection_intelligence.h"

#include <QtTest>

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
