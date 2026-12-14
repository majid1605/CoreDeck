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

QStringList TorBridgeSourceClient::builtInLines(const QString& transport) {
    if (transport == QStringLiteral("snowflake")) return {
        QStringLiteral("snowflake 192.0.2.3:80 2B280B23E1107BB62ABFC40DDCC8824814F80A72 fingerprint=2B280B23E1107BB62ABFC40DDCC8824814F80A72 url=https://1098762253.rsc.cdn77.org/ fronts=www.cdn77.com,www.phpmyadmin.net ice=stun:stun.l.google.com:19302,stun:stun.antisip.com:3478,stun:stun.bluesip.net:3478,stun:stun.dus.net:3478,stun:stun.epygi.com:3478 utls-imitate=hellorandomizedalpn"),
        QStringLiteral("snowflake 192.0.2.4:80 8838024498816A039FCBBAB14E6F40A0843051FA fingerprint=8838024498816A039FCBBAB14E6F40A0843051FA url=https://1098762253.rsc.cdn77.org/ fronts=www.cdn77.com,www.phpmyadmin.net ice=stun:stun.l.google.com:19302,stun:stun.antisip.com:3478,stun:stun.bluesip.net:3478,stun:stun.dus.net:3478,stun:stun.epygi.com:3478 utls-imitate=hellorandomizedalpn")
    };
    if (transport == QStringLiteral("meek-azure") || transport == QStringLiteral("meek_lite")) return {
        QStringLiteral("meek_lite 192.0.2.20:80 97700DFE9F483596DDA6264C4D7DF7641E1E39CE url=https://meek.azureedge.net/ front=ajax.aspnetcdn.com")
    };
    if (transport == QStringLiteral("conjure")) return {
        QStringLiteral("conjure 192.0.2.3:80 2B280B23E1107BB62ABFC40DDCC8824814F80A72 url=https://registration.refraction.network/api fronts=cdn.sstatic.net,assets.cloud.censys.io transport=min")
    };
    if (transport == QStringLiteral("dnstt")) return {
        QStringLiteral("dnstt 192.0.2.4:1 A998F319ADB60EE344540EC4B21524CC484F96BE doh=https://dns.google/dns-query pubkey=241169008830694749fe96bb070c4855c5bb5b9c47b3833ed7d88521ba30a43f domain=t.ruhnama.net"),
        QStringLiteral("dnstt 192.0.2.4:2 80EEFA4F4875ED2B7B5A86DF2D7588AD32E29F15 doh=https://dns.google/dns-query pubkey=a2fb71077eeaa54a02cda7a90be306af5d299ab21822a8b277d4eacbc9168631 domain=t2.bypasscensorship.org"),
        QStringLiteral("dnstt 192.0.2.4:3 74D409BED3E2F881F365543A72C8F079CB84FFEB doh=https://dns.google/dns-query pubkey=c596c458fc3453dc40903ab235f5854a2609831075640c4c5584f76de05b8271 domain=t.arkadag.org")
    };
    return {};
}

void TorBridgeSourceClient::fetchNextAggregate() {
    if (cancelled_ || !aggregateMode_) return;
    if (aggregateQueue_.isEmpty()) {
        QSet<QString> seen;
        QStringList unique;
        for (const QString& line : aggregateLines_)
            if (!seen.contains(line)) { seen.insert(line); unique.append(line); }
        const QString source = QStringLiteral("OnionHop collector + built-in bridge sources (%1)")
            .arg(aggregateSources_.join(QStringLiteral(", ")));
        aggregateMode_ = false;
        emit sourceFetched(unique, source, unique.isEmpty()
            ? QStringLiteral("No bridge source returned any usable lines.") : QString());
        return;
    }
    transport_ = aggregateQueue_.takeFirst();
    mirrorIndex_ = 0;
    const QStringList builtIns = builtInLines(transport_);
    if (!builtIns.isEmpty()) {
        aggregateLines_.append(builtIns);
        aggregateSources_.append(transport_);
        QTimer::singleShot(0, this, &TorBridgeSourceClient::fetchNextAggregate);
        return;
    }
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
        aggregateQueue_ = {QStringLiteral("obfs4"), QStringLiteral("webtunnel"), QStringLiteral("vanilla"),
                           QStringLiteral("snowflake"), QStringLiteral("meek-azure"), QStringLiteral("conjure"),
                           QStringLiteral("dnstt")};
        fetchNextAggregate();
        return;
    }
    if (transport_ == QStringLiteral("meek_lite")) transport_ = QStringLiteral("meek-azure");
    const QStringList builtIns = builtInLines(transport_);
    if (!builtIns.isEmpty()) {
        emit sourceFetched(builtIns, QStringLiteral("built-in:") + transport_, {});
        return;
    }
    if (transport_ != QStringLiteral("obfs4") && transport_ != QStringLiteral("webtunnel")
        && transport_ != QStringLiteral("vanilla")) {
        emit sourceFetched({}, {}, QStringLiteral("No bridge source is configured for this transport."));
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
