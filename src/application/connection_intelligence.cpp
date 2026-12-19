#include "application/connection_intelligence.h"

#include <QtMath>
#include <algorithm>

namespace coredeck {
namespace {
QDateTime parseUtc(const QString& value)
{
    QDateTime parsed = QDateTime::fromString(value, Qt::ISODateWithMs);
    if (!parsed.isValid()) parsed = QDateTime::fromString(value, Qt::ISODate);
    if (!parsed.isValid()) return {};
    return parsed.toUTC();
}
}

QVector<RankedServer> ConnectionIntelligence::rankServers(const QList<Server>& servers,
                                                           const QDateTime& nowUtc,
                                                           int maximumAgeMinutes)
{
    QVector<RankedServer> ranked;
    if (!nowUtc.isValid() || maximumAgeMinutes <= 0) return ranked;

    for (const Server& server : servers) {
        if (!server.enabled || server.realTestStatus.compare(QStringLiteral("success"), Qt::CaseInsensitive) != 0 ||
            server.realLatencyMs < 0) {
            continue;
        }

        const QDateTime testedAt = parseUtc(server.realTestedAtUtc);
        if (!testedAt.isValid()) continue;
        const qint64 ageSeconds = testedAt.secsTo(nowUtc.toUTC());
        if (ageSeconds < -300 || ageSeconds > static_cast<qint64>(maximumAgeMinutes) * 60)
            continue;

        const double ageMinutes = qMax(0.0, static_cast<double>(ageSeconds) / 60.0);
        const double latency = static_cast<double>(server.realLatencyMs);
        const double latencyScore = 100.0 / (1.0 + latency / 50.0);

        double speedMbps = 0.0;
        if (server.speedTestStatus.compare(QStringLiteral("success"), Qt::CaseInsensitive) == 0 &&
            server.downloadSpeedMbps > 0.0) {
            const QDateTime speedAt = parseUtc(server.speedTestedAtUtc);
            if (speedAt.isValid() && speedAt.secsTo(nowUtc.toUTC()) >= -300 &&
                speedAt.secsTo(nowUtc.toUTC()) <= static_cast<qint64>(maximumAgeMinutes) * 60)
                speedMbps = server.downloadSpeedMbps;
        }
        const double speedScore = speedMbps > 0.0 ? 12.0 * qLn(1.0 + speedMbps) / qLn(2.0) : 0.0;
        const double freshnessPenalty = 10.0 * ageMinutes / static_cast<double>(maximumAgeMinutes);
        const double tcpBonus = server.tcpTestStatus.compare(QStringLiteral("success"), Qt::CaseInsensitive) == 0 ? 3.0 : 0.0;
        const double score = 30.0 + latencyScore + speedScore + tcpBonus - freshnessPenalty;

        QString explanation = QStringLiteral("Verified tunnel · %1 ms · tested %2 min ago")
            .arg(server.realLatencyMs).arg(qRound(ageMinutes));
        if (speedMbps > 0.0)
            explanation += QStringLiteral(" · %1 Mbps").arg(speedMbps, 0, 'f', 1);
        ranked.append({server, score, explanation});
    }

    std::sort(ranked.begin(), ranked.end(), [](const RankedServer& left, const RankedServer& right) {
        if (!qFuzzyCompare(left.score + 1.0, right.score + 1.0))
            return left.score > right.score;
        if (left.server.realLatencyMs != right.server.realLatencyMs)
            return left.server.realLatencyMs < right.server.realLatencyMs;
        return left.server.id.toString(QUuid::WithoutBraces) < right.server.id.toString(QUuid::WithoutBraces);
    });
    return ranked;
}

} // namespace coredeck
