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

QStringList TorBridgeSourceClient::builtInLines(const QString& transport) {
    Q_UNUSED(transport);
    // Never ship documentation-range placeholder addresses as usable bridges.
    return {};
}

void TorBridgeSourceClient::fetch(const QString& transport, const QString& category,
                                  const QString& ipVersion) {
    cancel();
    transport_ = transport.trimmed().toLower();
    category_ = category.trimmed();
    ipVersion_ = ipVersion.trimmed();
    mirrorIndex_ = 0;
    cancelled_ = false;

    if (transport_ != QStringLiteral("obfs4") && transport_ != QStringLiteral("webtunnel")
        && transport_ != QStringLiteral("vanilla") && transport_ != QStringLiteral("snowflake")
        && transport_ != QStringLiteral("meek-azure") && transport_ != QStringLiteral("conjure")) {
        emit sourceFetched({}, {}, QStringLiteral("No public bridge source is configured for this transport."));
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
            emit sourceFetched(lines, source, {});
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
            emit sourceFetched(lines, QStringLiteral("Local bridge cache"), reason);
            return;
        }
    }
    emit sourceFetched({}, {}, reason);
}

void TorBridgeSourceClient::cancel() {
    cancelled_ = true;
    if (reply_) {
        disconnect(reply_, nullptr, this, nullptr);
        reply_->abort();
        reply_->deleteLater();
        reply_ = nullptr;
    }
}

} // namespace coredeck
