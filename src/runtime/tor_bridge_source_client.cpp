#include "runtime/tor_bridge_source_client.h"

#include "infrastructure/storage_paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QSet>
#include <QTimer>
#include <QUrl>

namespace coredeck {
namespace {
const QStringList mirrorBases{
    QStringLiteral("https://raw.githubusercontent.com/center2055/OnionHop-Bridges-Collector/main/bridge/"),
    QStringLiteral("https://center2055.github.io/OnionHop-Bridges-Collector/bridge/")
};
}

TorBridgeSourceClient::TorBridgeSourceClient(QObject* parent)
    : QObject(parent), manager_(new QNetworkAccessManager(this)) {}

void TorBridgeSourceClient::fetchNextAggregate() {
    if (cancelled_ || !aggregateMode_) return;
    if (aggregateQueue_.isEmpty()) {
        QSet<QString> seen;
        QStringList unique;
        for (const QString& line : aggregateLines_)
            if (!seen.contains(line)) { seen.insert(line); unique.append(line); }
        const QString source = QStringLiteral("OnionHop bridge collector (%1)")
            .arg(aggregateSources_.join(QStringLiteral(", ")));
        aggregateMode_ = false;
        emit sourceFetched(unique, source, unique.isEmpty()
            ? QStringLiteral("No bridge source returned any usable lines.") : QString());
        return;
    }
    transport_ = aggregateQueue_.takeFirst();
    mirrorIndex_ = 0;
    // Always fetch the collector's current list. The old built-in lines contain
    // RFC 5737 documentation IPs; those are placeholders, not probe targets.
    requestMirror();
}

QString TorBridgeSourceClient::fileName() const {
    const QString name = transport_.toLower();
    const bool fronted = name == QStringLiteral("snowflake") || name == QStringLiteral("meek-azure")
        || name == QStringLiteral("conjure");
    const QString ipv6 = !fronted && ipVersion_.compare(QStringLiteral("IPv6"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("_ipv6") : QString();
    QString suffix;
    if (category_ == QStringLiteral("Tested & Active")) suffix = QStringLiteral("_tested");
    else if (!fronted && category_ == QStringLiteral("Fresh (72h)")) suffix = QStringLiteral("_72h");
    return name + ipv6 + suffix + QStringLiteral(".txt");
}

QString TorBridgeSourceClient::cachePath() const {
    return QDir(StoragePaths::dataDirectory()).filePath(
        QStringLiteral("tor/bridge-cache/") + fileName());
}

QStringList TorBridgeSourceClient::parseLines(const QByteArray& data) {
    QStringList result;
    QSet<QString> seen;
    const QString text = QString::fromUtf8(data);
    for (QString line : text.split(QLatin1Char('\n'))) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        if (line.startsWith(QStringLiteral("Bridge "), Qt::CaseInsensitive))
            line = line.mid(7).trimmed();
        if (line.isEmpty() || line.contains(QLatin1Char('\r')) || line.contains(QChar::Null)) continue;
        if (!seen.contains(line)) { seen.insert(line); result.append(line); }
    }
    return result;
}


void TorBridgeSourceClient::fetch(const QString& transport, const QString& category,
                                  const QString& ipVersion) {
    cancel();
    transport_ = transport.trimmed().toLower();
    category_ = category.trimmed();
    ipVersion_ = ipVersion.trimmed();
    mirrorIndex_ = 0;
    cancelled_ = false;
    aggregateMode_ = false;
    aggregateQueue_.clear();
    aggregateLines_.clear();
    aggregateSources_.clear();

    if (transport_ == QStringLiteral("all")) {
        aggregateMode_ = true;
        // These are the transports currently published by the collector.
        // DNSTT has no feed there; users can still paste DNSTT bridge lines manually.
        aggregateQueue_ = {QStringLiteral("obfs4"), QStringLiteral("webtunnel"), QStringLiteral("vanilla"),
                           QStringLiteral("snowflake"), QStringLiteral("meek-azure"), QStringLiteral("conjure")};
        fetchNextAggregate();
        return;
    }
    if (transport_ == QStringLiteral("meek_lite")) transport_ = QStringLiteral("meek-azure");
    static const QSet<QString> supported{
        QStringLiteral("obfs4"), QStringLiteral("webtunnel"), QStringLiteral("vanilla"),
        QStringLiteral("snowflake"), QStringLiteral("meek-azure"), QStringLiteral("conjure")
    };
    if (!supported.contains(transport_)) {
        emit sourceFetched({}, {}, QStringLiteral("No live bridge feed is available for this transport. Paste bridge lines manually or choose a supported source."));
        return;
    }
    requestMirror();
}

void TorBridgeSourceClient::requestMirror() {
    if (cancelled_) return;
    if (mirrorIndex_ >= mirrorBases.size()) {
        finishWithCacheOrError(QStringLiteral("All bridge mirrors are unavailable or returned an empty list."));
        return;
    }
    const QUrl url(mirrorBases.at(mirrorIndex_) + fileName());
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("CoreDeck-TorBridgeSource/1.0"));
    emit progressChanged(QStringLiteral("Fetching %1").arg(url.host()));
    reply_ = manager_->get(request);
    QTimer::singleShot(15000, reply_, [reply = reply_] { if (reply && reply->isRunning()) reply->abort(); });
    connect(reply_, &QNetworkReply::finished, this, [this] {
        QNetworkReply* reply = reply_;
        reply_ = nullptr;
        if (!reply) return;
        const QByteArray payload = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError
            && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 200
            && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() < 300;
        const QString source = reply->url().toString();
        reply->deleteLater();
        const QStringList lines = ok ? parseLines(payload) : QStringList{};
        if (!lines.isEmpty()) {
            const QString path = cachePath();
            QDir().mkpath(QFileInfo(path).absolutePath());
            QSaveFile cache(path);
            if (cache.open(QIODevice::WriteOnly | QIODevice::Text)) {
                const QByteArray bytes = (lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
                if (cache.write(bytes) == bytes.size()) cache.commit();
            }
            if (aggregateMode_) {
                aggregateLines_.append(lines);
                aggregateSources_.append(transport_);
                fetchNextAggregate();
            } else {
                emit sourceFetched(lines, source, {});
            }
            return;
        }
        ++mirrorIndex_;
        requestMirror();
    });
}

void TorBridgeSourceClient::finishWithCacheOrError(const QString& reason) {
    QFile cache(cachePath());
    if (cache.open(QIODevice::ReadOnly)) {
        const QStringList lines = parseLines(cache.readAll());
        if (!lines.isEmpty()) {
            if (aggregateMode_) {
                aggregateLines_.append(lines);
                aggregateSources_.append(transport_ + QStringLiteral(" (cache)"));
                fetchNextAggregate();
            } else {
                emit sourceFetched(lines, QStringLiteral("Local bridge cache"), reason);
            }
            return;
        }
    }
    if (aggregateMode_) {
        fetchNextAggregate();
        return;
    }
    emit sourceFetched({}, {}, reason);
}

void TorBridgeSourceClient::cancel() {
    cancelled_ = true;
    aggregateMode_ = false;
    aggregateQueue_.clear();
    if (reply_) {
        disconnect(reply_, nullptr, this, nullptr);
        reply_->abort();
        reply_->deleteLater();
        reply_ = nullptr;
    }
}

} // namespace coredeck
