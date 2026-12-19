#include "application/connection_intelligence.h"

#include <QtMath>
#include <QCryptographicHash>
#include <QAbstractSocket>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QNetworkAddressEntry>
#include <QStringList>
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

QString ConnectionIntelligence::networkFingerprint()
{
    QStringList addresses;
    for (const QNetworkInterface& interface : QNetworkInterface::allInterfaces()) {
        const auto flags = interface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) ||
            !flags.testFlag(QNetworkInterface::IsRunning) ||
            flags.testFlag(QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry& entry : interface.addressEntries()) {
            const QHostAddress address = entry.ip();
            if (address.isNull() || address.isLoopback() || address.isLinkLocal()) continue;
            if (address.protocol() != QAbstractSocket::IPv4Protocol &&
                address.protocol() != QAbstractSocket::IPv6Protocol)
                continue;
            addresses.append(interface.name() + QLatin1Char('|') +
                QString::number(static_cast<int>(address.protocol())) + QLatin1Char('|') +
                address.toString() + QLatin1Char('|') + entry.netmask().toString());
        }
    }
    if (addresses.isEmpty()) return {};
    std::sort(addresses.begin(), addresses.end());
    const QByteArray material = addresses.join(QLatin1Char('\n')).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(material, QCryptographicHash::Sha256).toHex());
}

QVector<RankedServer> ConnectionIntelligence::rankServers(const QList<Server>& servers,
                                                           const QDateTime& nowUtc,
                                                           int maximumAgeMinutes,
                                                           const QHash<QUuid, QList<ServerTestHistory>>& history)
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
        const QDateTime tcpAt = parseUtc(server.tcpTestedAtUtc);
        const qint64 tcpAgeSeconds = tcpAt.isValid() ? tcpAt.secsTo(nowUtc.toUTC()) : -1;
        const bool tcpIsFresh = tcpAt.isValid() && tcpAgeSeconds >= -300 &&
            tcpAgeSeconds <= static_cast<qint64>(maximumAgeMinutes) * 60;
        const double tcpBonus = tcpIsFresh &&
            server.tcpTestStatus.compare(QStringLiteral("success"), Qt::CaseInsensitive) == 0 ? 3.0 : 0.0;

        int sampleCount = 0;
        int successfulSamples = 0;
        QVector<double> successfulLatencies;
        for (const ServerTestHistory& sample : history.value(server.id)) {
            if (sample.mode.compare(QStringLiteral("real"), Qt::CaseInsensitive) != 0 ||
                sample.result.startsWith(QStringLiteral("Auto Select probe pending"), Qt::CaseInsensitive))
                continue;
            const QDateTime sampleAt = parseUtc(sample.testedAtUtc);
            if (!sampleAt.isValid()) continue;
            const qint64 sampleAge = sampleAt.secsTo(nowUtc.toUTC());
            if (sampleAge < -300 || sampleAge > static_cast<qint64>(maximumAgeMinutes) * 60)
                continue;
            ++sampleCount;
            if (sample.status.compare(QStringLiteral("success"), Qt::CaseInsensitive) == 0) {
                ++successfulSamples;
                if (sample.metric >= 0.0) successfulLatencies.append(sample.metric);
            }
            if (sampleCount >= 8) break;
        }
        const double successRate = sampleCount > 0
            ? static_cast<double>(successfulSamples) / static_cast<double>(sampleCount) : 1.0;
        double jitterMs = 0.0;
        if (successfulLatencies.size() > 1) {
            double mean = 0.0;
            for (double value : successfulLatencies) mean += value;
            mean /= static_cast<double>(successfulLatencies.size());
            double variance = 0.0;
            for (double value : successfulLatencies) {
                const double delta = value - mean;
                variance += delta * delta;
            }
            jitterMs = qSqrt(variance / static_cast<double>(successfulLatencies.size()));
        }
        const double reliabilityBonus = 12.0 * successRate;
        const double lossPenalty = 30.0 * (1.0 - successRate);
        const double jitterPenalty = qMin(18.0, jitterMs / 10.0);
        const double score = 30.0 + latencyScore + speedScore + tcpBonus +
            reliabilityBonus - freshnessPenalty - lossPenalty - jitterPenalty;

        QString explanation = QStringLiteral("Verified tunnel · %1 ms · tested %2 min ago")
            .arg(server.realLatencyMs).arg(qRound(ageMinutes));
        if (speedMbps > 0.0)
            explanation += QStringLiteral(" · %1 Mbps").arg(speedMbps, 0, 'f', 1);
        if (sampleCount > 0)
            explanation += QStringLiteral(" · reliability %1% · jitter %2 ms")
                .arg(qRound(successRate * 100.0)).arg(qRound(jitterMs));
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
