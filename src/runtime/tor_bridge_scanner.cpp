#include "runtime/tor_bridge_scanner.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QRegularExpression>
#include <QSslSocket>
#include <QTimer>
#include <QUrl>
#include <QSet>
#include <algorithm>
#include <climits>

namespace coredeck {
namespace {
QString firstFront(const QString& line) {
    // Tor bridge lines may provide several comma-separated fronts. Prefer the
    // plural field (same precedence as OnionHop) and always select one hostname,
    // never pass the comma-joined value to DNS resolution.
    const QRegularExpression plural(QStringLiteral("(?:^|\\s)fronts=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
    const auto many = plural.match(line);
    if (many.hasMatch()) return many.captured(1).section(QLatin1Char(','), 0, 0);
    const QRegularExpression singular(QStringLiteral("(?:^|\\s)front=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
    const auto one = singular.match(line);
    if (one.hasMatch()) return one.captured(1).section(QLatin1Char(','), 0, 0);
    return {};
}

QString urlHost(const QString& value, QString* path, quint16* port) {
    QUrl url(value);
    if (url.scheme().isEmpty()) url = QUrl(QStringLiteral("https://") + value);
    if (!url.isValid() || url.host().isEmpty()) return {};
    if (path) *path = url.path().isEmpty() ? QStringLiteral("/") : url.path();
    if (path && !url.query().isEmpty()) *path += QLatin1Char('?') + url.query();
    if (port) *port = static_cast<quint16>(url.port(443));
    return url.host();
}
}

TorBridgeScanner::TorBridgeScanner(QObject* parent, bool allowPrivateTargetsForTesting,
                                   int probeTimeoutMsForTesting)
    : QObject(parent), allowPrivateTargetsForTesting_(allowPrivateTargetsForTesting),
      probeTimeoutMsForTesting_(qMax(0, probeTimeoutMsForTesting)) {}
bool TorBridgeScanner::isScanning() const noexcept { return scanning_; }
int TorBridgeScanner::peakConcurrentProbes() const noexcept { return peakConcurrentProbes_; }

QStringList TorBridgeScanner::prioritizeForSmartConnect(
    const QVariantList& probeResults, const QStringList& fallbackLines) {
    QStringList reachableFixed, reachableFronted, untested, failed, sourceOrder;
    QHash<QString, QVariantMap> resultByLine;
    QSet<QString> seenResults;
    for (const QVariant& value : probeResults) {
        const QVariantMap result = value.toMap();
        const QString line = result.value(QStringLiteral("line")).toString().trimmed();
        if (line.isEmpty() || seenResults.contains(line)) continue;
        seenResults.insert(line);
        sourceOrder.append(line);
        resultByLine.insert(line, result);
    }
    const auto transportOf = [](const QString& line) {
        QString first = line.trimmed();
        if (first.startsWith(QStringLiteral("Bridge "), Qt::CaseInsensitive)) first = first.mid(7).trimmed();
        first = first.section(QLatin1Char(' '), 0, 0).toLower();
        if (first == QStringLiteral("meek-azure")) first = QStringLiteral("meek_lite");
        if (first.contains(QLatin1Char(':')) || first.startsWith(QLatin1Char('['))) return QStringLiteral("vanilla");
        return first;
    };
    const QSet<QString> fronted{QStringLiteral("snowflake"), QStringLiteral("meek"),
        QStringLiteral("meek_lite"), QStringLiteral("conjure"), QStringLiteral("dnstt")};
    for (const QString& line : sourceOrder) {
        const QVariantMap result = resultByLine.value(line);
        if (!result.value(QStringLiteral("tested"), false).toBool()) { untested.append(line); continue; }
        if (!result.value(QStringLiteral("reachable"), false).toBool()) { failed.append(line); continue; }
        if (fronted.contains(transportOf(line))) reachableFronted.append(line);
        else reachableFixed.append(line);
    }
    std::sort(reachableFixed.begin(), reachableFixed.end(), [&](const QString& left, const QString& right) {
        return resultByLine.value(left).value(QStringLiteral("latencyMs"), INT_MAX).toInt()
            < resultByLine.value(right).value(QStringLiteral("latencyMs"), INT_MAX).toInt();
    });
    QStringList ordered;
    QSet<QString> seen;
    const auto appendUnique = [&](const QStringList& lines) {
        for (const QString& line : lines) if (!line.trimmed().isEmpty() && !seen.contains(line)) {
            seen.insert(line); ordered.append(line);
        }
    };
    appendUnique(reachableFixed);
    // Front/broker TLS handshake latency is not bridge latency; preserve source order for these transports.
    appendUnique(reachableFronted);
    appendUnique(untested);
    appendUnique(failed);
    appendUnique(fallbackLines);
    return ordered;
}

bool TorBridgeScanner::parseBridge(const QString& source, Probe* probe, QString* error,
                                   bool allowPrivateTargetsForTesting) {
    QString line = source.trimmed();
    if (line.startsWith(QStringLiteral("Bridge "), Qt::CaseInsensitive))
        line = line.mid(7).trimmed();
    if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
        if (error) *error = QStringLiteral("Empty bridge line");
        return false;
    }

    QString transport;
    const int firstSpace = line.indexOf(QLatin1Char(' '));
    if (firstSpace > 0) {
        const QString candidate = line.left(firstSpace).toLower();
        static const QSet<QString> known{
            QStringLiteral("obfs4"), QStringLiteral("snowflake"), QStringLiteral("webtunnel"),
            QStringLiteral("meek_lite"), QStringLiteral("meek-azure"), QStringLiteral("meek"),
            QStringLiteral("conjure"), QStringLiteral("dnstt"), QStringLiteral("vanilla"),
            QStringLiteral("obfs3"), QStringLiteral("obfs2"), QStringLiteral("scramblesuit")
        };
        if (known.contains(candidate)) {
            transport = candidate;
            line = line.mid(firstSpace + 1).trimmed();
        }
    }

    QString host;
    quint16 port = 0;
    QString path;
    bool fronted = false;
    const bool webTunnel = transport == QStringLiteral("webtunnel");

    if (webTunnel) {
        const QRegularExpression urlPattern(QStringLiteral("(?:^|\\s)url=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
        const auto match = urlPattern.match(line);
        if (match.hasMatch()) host = urlHost(match.captured(1), &path, &port);
    } else if (transport == QStringLiteral("snowflake") || transport == QStringLiteral("meek_lite")
        || transport == QStringLiteral("meek-azure") || transport == QStringLiteral("meek")
        || transport == QStringLiteral("conjure")) {
        const QString front = firstFront(line);
        if (!front.isEmpty()) { host = front; port = 443; fronted = true; }
        if (host.isEmpty()) {
            const QRegularExpression sqsPattern(QStringLiteral("(?:^|\\s)sqsqueue=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
            const auto sqs = sqsPattern.match(line);
            if (sqs.hasMatch()) { host = urlHost(sqs.captured(1), nullptr, &port); fronted = !host.isEmpty(); }
        }
        if (host.isEmpty()) {
            const QRegularExpression urlPattern(QStringLiteral("(?:^|\\s)url=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
            const auto match = urlPattern.match(line);
            if (match.hasMatch()) { host = urlHost(match.captured(1), nullptr, &port); fronted = !host.isEmpty(); }
        }
    } else if (transport == QStringLiteral("dnstt")) {
        const QRegularExpression dohPattern(QStringLiteral("(?:^|\\s)doh=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
        const auto doh = dohPattern.match(line);
        if (doh.hasMatch()) { host = urlHost(doh.captured(1), nullptr, &port); fronted = !host.isEmpty(); }
        if (host.isEmpty()) {
            const QRegularExpression dotPattern(QStringLiteral("(?:^|\\s)dot=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
            const auto dot = dotPattern.match(line);
            if (dot.hasMatch()) {
                host = dot.captured(1).section(QLatin1Char(':'), 0, 0);
                port = 853;
                fronted = !host.isEmpty();
            }
        }
    }

    if (host.isEmpty()) {
        const QRegularExpression endpoint(QStringLiteral("(?:^|\\s)(\\[[^\\]]+\\]|[^\\s:]+):(\\d{1,5})(?:\\s|$)"));
        const auto match = endpoint.match(line);
        if (match.hasMatch()) {
            host = match.captured(1);
            if (host.startsWith(QLatin1Char('[')) && host.endsWith(QLatin1Char(']')))
                host = host.mid(1, host.size() - 2);
            bool ok = false;
            const uint value = match.captured(2).toUInt(&ok);
            if (ok && value > 0 && value <= 65535) port = static_cast<quint16>(value);
        }
    }

    if (host.isEmpty() || port == 0) {
        if (error) *error = QStringLiteral("No transport endpoint could be extracted");
        return false;
    }
    // Populate the row even when the endpoint is intentionally rejected, so
    // the UI can show which transport failed and why instead of hiding it as "unknown".
    probe->line = source.trimmed();
    probe->transport = transport.isEmpty() ? QStringLiteral("vanilla") : transport;
    probe->host = host;
    probe->port = port;
    probe->path = path;
    probe->webTunnel = webTunnel;
    probe->fronted = fronted;

    const QString normalizedHost = host.toLower();
    if (!allowPrivateTargetsForTesting && (normalizedHost == QStringLiteral("0.0.0.0") || normalizedHost == QStringLiteral("::")
        || normalizedHost == QStringLiteral("localhost") || normalizedHost == QStringLiteral("127.0.0.1")
        || normalizedHost == QStringLiteral("::1") || normalizedHost.startsWith(QStringLiteral("192.0.2."))
        || normalizedHost.startsWith(QStringLiteral("198.51.100."))
        || normalizedHost.startsWith(QStringLiteral("203.0.113."))
        || normalizedHost.startsWith(QStringLiteral("2001:db8:")))) {
        if (error) *error = QStringLiteral("Local, wildcard, or documentation-only bridge endpoints are not scanned");
        return false;
    }
    return true;
}

void TorBridgeScanner::scan(const QStringList& bridgeLines) {
    // Replacing an active scan is not a user cancellation. Silently retire its
    // sockets so its queued finished signal cannot be mistaken for completion
    // of the new scan by the UI.
    if (scanning_) {
        const auto sockets = activeProbes_.keys();
        for (QSslSocket* socket : sockets) {
            if (timeouts_.contains(socket)) timeouts_.value(socket)->stop();
            socket->abort();
            socket->deleteLater();
        }
        activeProbes_.clear();
        timeouts_.clear();
        responseBuffers_.clear();
        certificateMismatch_.clear();
        probeStartedMs_.clear();
        pending_.clear();
        scanning_ = false;
    }
    pending_.clear();
    completed_ = 0;
    reachable_ = 0;
    cancelled_ = false;
    peakConcurrentProbes_ = 0;
    total_ = bridgeLines.size();
    for (const QString& line : bridgeLines) {
        Probe probe;
        QString error;
        if (parseBridge(line, &probe, &error, allowPrivateTargetsForTesting_)) pending_.enqueue(probe);
        else {
            ++completed_;
            emit bridgeResult(QVariantMap{
                {QStringLiteral("line"), line},
                {QStringLiteral("transport"), probe.transport.isEmpty() ? QStringLiteral("unknown") : probe.transport},
                {QStringLiteral("host"), probe.host},
                {QStringLiteral("port"), probe.port},
                {QStringLiteral("reachable"), false},
                {QStringLiteral("tested"), true},
                {QStringLiteral("latencyMs"), QVariant()},
                {QStringLiteral("testMethod"), QStringLiteral("Parse / validation")},
                {QStringLiteral("status"), error}
            });
        }
    }
    total_ = completed_ + pending_.size();
    scanning_ = !pending_.isEmpty();
    emit progressChanged(completed_, total_);
    if (!scanning_) { emit finished(0, total_, false); return; }
    startNext();
}

void TorBridgeScanner::cancel() {
    if (!scanning_) return;
    cancelled_ = true;
    scanning_ = false;
    const auto sockets = activeProbes_.keys();
    for (QSslSocket* socket : sockets) {
        if (timeouts_.contains(socket)) timeouts_.value(socket)->stop();
        socket->abort();
        socket->deleteLater();
    }
    activeProbes_.clear();
    timeouts_.clear();
    responseBuffers_.clear();
    certificateMismatch_.clear();
    probeStartedMs_.clear();
    pending_.clear();
    emit finished(reachable_, total_, true);
}

void TorBridgeScanner::startNext() {
    if (!scanning_) return;
    constexpr int maxConcurrent = 20;
    while (!pending_.isEmpty() && activeProbes_.size() < maxConcurrent) {
        const Probe probe = pending_.dequeue();
        auto* socket = new QSslSocket(this);
        auto* timeout = new QTimer(socket);
        timeout->setSingleShot(true);
        activeProbes_.insert(socket, probe);
        peakConcurrentProbes_ = qMax(peakConcurrentProbes_, static_cast<int>(activeProbes_.size()));
        timeouts_.insert(socket, timeout);
        responseBuffers_.insert(socket, {});
        probeStartedMs_.insert(socket, QDateTime::currentMSecsSinceEpoch());

        connect(timeout, &QTimer::timeout, this, [this, socket] {
            if (activeProbes_.contains(socket))
                completeProbe(socket, false, QStringLiteral("Connection timed out"));
        });
        connect(socket, &QSslSocket::connected, this, [this, socket] {
            if (!activeProbes_.contains(socket)) return;
            const Probe probe = activeProbes_.value(socket);
            if (probe.webTunnel || probe.fronted) return;
            completeProbe(socket, true, QStringLiteral("TCP reachable (preflight only)"));
        });
        connect(socket, &QSslSocket::encrypted, this, [this, socket] {
            if (!activeProbes_.contains(socket)) return;
            Probe& probe = activeProbes_[socket];
            if (!probe.webTunnel) {
                completeProbe(socket, true, QStringLiteral("Front TLS reachable (preflight only)"));
                return;
            }
            static const QByteArray webSocketKey("dGhlIHNhbXBsZSBub25jZQ==");
            const QByteArray acceptInput = webSocketKey + QByteArrayLiteral("258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
            probe.expectedWebSocketAccept = QString::fromLatin1(
                QCryptographicHash::hash(acceptInput, QCryptographicHash::Sha1).toBase64());
            const QByteArray request = QByteArrayLiteral("GET ") + probe.path.toUtf8()
                + QByteArrayLiteral(" HTTP/1.1\r\nHost: ") + probe.host.toUtf8()
                + QByteArrayLiteral("\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: ")
                + webSocketKey + QByteArrayLiteral("\r\nUser-Agent: CoreDeck-TorBridgeScanner/1.0\r\n\r\n");
            socket->write(request);
            socket->flush();
            timeouts_.value(socket)->start(probeTimeoutMsForTesting_ > 0 ? probeTimeoutMsForTesting_ : 5000);
        });
        connect(socket, &QSslSocket::readyRead, this, [this, socket] {
            if (!activeProbes_.contains(socket) || !activeProbes_.value(socket).webTunnel) return;
            responseBuffers_[socket].append(socket->readAll());
            if (!responseBuffers_.value(socket).contains(QByteArrayLiteral("\r\n\r\n"))) return;
            const QString response = QString::fromLatin1(responseBuffers_.value(socket));
            // Match OnionHop's scanner: the WebTunnel endpoint is considered live when
            // the exact URL path completes a WebSocket 101 upgrade. Do not reject it
            // solely because a CDN presents a non-standard Sec-WebSocket-Accept header.
            const bool switchingProtocols = response.startsWith(QStringLiteral("HTTP/1.1 101"))
                || response.startsWith(QStringLiteral("HTTP/1.0 101"));
            completeProbe(socket, switchingProtocols,
                switchingProtocols
                    ? QStringLiteral("WebTunnel WebSocket upgrade verified")
                    : QStringLiteral("WebTunnel endpoint did not return HTTP 101"));
        });
        connect(socket, &QSslSocket::sslErrors, this, [this, socket](const QList<QSslError>& errors) {
            if (!activeProbes_.contains(socket)) return;
            const bool onlyFrontMismatch = !errors.isEmpty() && std::all_of(
                errors.cbegin(), errors.cend(), [](const QSslError& error) {
                    return error.error() == QSslError::HostNameMismatch;
                });
            if (!onlyFrontMismatch) return;
            socket->ignoreSslErrors(errors);
            certificateMismatch_.insert(socket);
        });
        connect(socket, &QSslSocket::errorOccurred, this, [this, socket](QAbstractSocket::SocketError) {
            if (!activeProbes_.contains(socket)) return;
            completeProbe(socket, false, socket->errorString());
        });

        if (probe.webTunnel || probe.fronted) {
            socket->connectToHostEncrypted(probe.host, probe.port);
            timeout->start(probeTimeoutMsForTesting_ > 0 ? probeTimeoutMsForTesting_ : 7000);
        } else {
            socket->connectToHost(probe.host, probe.port);
            timeout->start(probeTimeoutMsForTesting_ > 0 ? probeTimeoutMsForTesting_ : 5000);
        }
    }

    if (pending_.isEmpty() && activeProbes_.isEmpty()) {
        scanning_ = false;
        emit finished(reachable_, total_, cancelled_);
    }
}

void TorBridgeScanner::completeProbe(QSslSocket* socket, bool reachable, const QString& status) {
    if (!scanning_ || !activeProbes_.contains(socket)) return;
    const Probe probe = activeProbes_.take(socket);
    if (timeouts_.contains(socket)) {
        timeouts_.take(socket)->stop();
    }
    responseBuffers_.remove(socket);
    const bool certificateMismatch = certificateMismatch_.contains(socket);
    certificateMismatch_.remove(socket);
    const qint64 elapsed = qMax<qint64>(0, QDateTime::currentMSecsSinceEpoch() - probeStartedMs_.take(socket));
    if (reachable) ++reachable_;
    ++completed_;
    socket->abort();
    socket->deleteLater();
    emit bridgeResult(QVariantMap{
        {QStringLiteral("line"), probe.line},
        {QStringLiteral("transport"), probe.transport},
        {QStringLiteral("host"), probe.host},
        {QStringLiteral("port"), probe.port},
        {QStringLiteral("reachable"), reachable},
        {QStringLiteral("tested"), true},
        {QStringLiteral("latencyMs"), elapsed},
        {QStringLiteral("testMethod"), probe.webTunnel ? QStringLiteral("TLS + WebSocket")
            : (probe.fronted ? QStringLiteral("Front TLS") : QStringLiteral("Bridge TCP"))},
        {QStringLiteral("status"), certificateMismatch
            ? QStringLiteral("%1 — certificate is not issued for this endpoint (front/CDN mismatch)").arg(status)
            : status},
        {QStringLiteral("certificateVerified"), !certificateMismatch}
    });
    emit progressChanged(completed_, total_);
    QTimer::singleShot(0, this, [this] { startNext(); });
}

} // namespace coredeck
