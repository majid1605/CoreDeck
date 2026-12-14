#include "runtime/tor_bridge_scanner.h"

#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSslSocket>
#include <QUrl>

namespace coredeck {
namespace {
QString firstFront(const QString& line) {
    const QRegularExpression singular(QStringLiteral("(?:^|\\\\s)front=([^\\\\s]+)"), QRegularExpression::CaseInsensitiveOption);
    const auto one = singular.match(line);
    if (one.hasMatch()) return one.captured(1);
    const QRegularExpression plural(QStringLiteral("(?:^|\\\\s)fronts=([^\\\\s]+)"), QRegularExpression::CaseInsensitiveOption);
    const auto many = plural.match(line);
    if (many.hasMatch()) return many.captured(1).section(QLatin1Char(','), 0, 0);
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

TorBridgeScanner::TorBridgeScanner(QObject* parent)
    : QObject(parent), socket_(new QSslSocket(this)) {
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (socket_->state() != QAbstractSocket::UnconnectedState)
            socket_->abort();
        completeCurrent(false, QStringLiteral("Connection timed out"));
    });
    connect(socket_, &QSslSocket::connected, this, [this] {
        if (current_.webTunnel) return; // WebTunnel is only accepted after TLS + WebSocket Upgrade.
        completeCurrent(true, current_.fronted
            ? QStringLiteral("Front TCP reachable (preflight only)")
            : QStringLiteral("TCP reachable (preflight only)"));
        socket_->disconnectFromHost();
    });
    connect(socket_, &QSslSocket::encrypted, this, [this] {
        if (!scanning_ || !current_.webTunnel) return;
        static const QByteArray webSocketKey("dGhlIHNhbXBsZSBub25jZQ==");
        const QByteArray acceptInput = webSocketKey + QByteArrayLiteral("258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
        current_.expectedWebSocketAccept = QString::fromLatin1(
            QCryptographicHash::hash(acceptInput, QCryptographicHash::Sha1).toBase64());
        const QByteArray request = QByteArrayLiteral("GET ") + current_.path.toUtf8()
            + QByteArrayLiteral(" HTTP/1.1\r\nHost: ") + current_.host.toUtf8()
            + QByteArrayLiteral("\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: ")
            + webSocketKey + QByteArrayLiteral("\r\nUser-Agent: CoreDeck-TorBridgeScanner/1.0\r\n\r\n");
        socket_->write(request);
        socket_->flush();
        timeout_.start(5000);
    });
    connect(socket_, &QSslSocket::readyRead, this, [this] {
        if (!scanning_ || !current_.webTunnel) return;
        responseBuffer_.append(socket_->readAll());
        if (!responseBuffer_.contains(QByteArrayLiteral("\r\n\r\n"))) return;
        timeout_.stop();
        const QString response = QString::fromLatin1(responseBuffer_);
        const bool switchingProtocols = response.startsWith(QStringLiteral("HTTP/1.1 101"))
            || response.startsWith(QStringLiteral("HTTP/1.0 101"));
        const QRegularExpression acceptPattern(QStringLiteral("(?:^|\\\\r\\\\n)Sec-WebSocket-Accept:\\\\s*([^\\\\r\\\\n]+)"),
            QRegularExpression::CaseInsensitiveOption);
        const auto match = acceptPattern.match(response);
        const bool acceptMatches = match.hasMatch()
            && match.captured(1).trimmed() == current_.expectedWebSocketAccept;
        completeCurrent(switchingProtocols && acceptMatches,
            switchingProtocols && acceptMatches
                ? QStringLiteral("WebTunnel WebSocket upgrade verified")
                : QStringLiteral("WebTunnel WebSocket upgrade was rejected"));
        socket_->disconnectFromHost();
    });
    connect(socket_, &QSslSocket::sslErrors, this, [this](const QList<QSslError>& errors) {
        if (!scanning_ || !current_.webTunnel) return;
        const QString detail = errors.isEmpty() ? QStringLiteral("TLS certificate validation failed")
            : errors.first().errorString();
        timeout_.stop();
        socket_->abort();
        completeCurrent(false, QStringLiteral("WebTunnel TLS failed: %1").arg(detail));
    });
    connect(socket_, &QSslSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!scanning_ || !timeout_.isActive()) return;
        timeout_.stop();
        completeCurrent(false, socket_->errorString());
    });
}

bool TorBridgeScanner::isScanning() const noexcept { return scanning_; }

bool TorBridgeScanner::parseBridge(const QString& source, Probe* probe, QString* error) {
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
    bool webTunnel = transport == QStringLiteral("webtunnel");

    if (webTunnel) {
        const QRegularExpression urlPattern(QStringLiteral("(?:^|\\\\s)url=([^\\\\s]+)"), QRegularExpression::CaseInsensitiveOption);
        const auto match = urlPattern.match(line);
        if (match.hasMatch()) host = urlHost(match.captured(1), &path, &port);
    } else if (transport == QStringLiteral("snowflake") || transport == QStringLiteral("meek_lite")
        || transport == QStringLiteral("meek-azure") || transport == QStringLiteral("meek")
        || transport == QStringLiteral("conjure")) {
        const QString front = firstFront(line);
        if (!front.isEmpty()) { host = front; port = 443; fronted = true; }
        if (host.isEmpty()) {
            const QRegularExpression urlPattern(QStringLiteral("(?:^|\\\\s)url=([^\\\\s]+)"), QRegularExpression::CaseInsensitiveOption);
            const auto match = urlPattern.match(line);
            if (match.hasMatch()) { host = urlHost(match.captured(1), nullptr, &port); fronted = !host.isEmpty(); }
        }
    } else if (transport == QStringLiteral("dnstt")) {
        const QRegularExpression dohPattern(QStringLiteral("(?:^|\\\\s)doh=([^\\\\s]+)"), QRegularExpression::CaseInsensitiveOption);
        const auto match = dohPattern.match(line);
        if (match.hasMatch()) { host = urlHost(match.captured(1), nullptr, &port); fronted = !host.isEmpty(); }
    }

    if (host.isEmpty()) {
        const QRegularExpression endpoint(QStringLiteral("(?:^|\\\\s)(\\\\[[^\\\\]]+\\\\]|[^\\\\s:]+):(\\\\d{1,5})(?:\\\\s|$)"));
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
    const QString normalizedHost = host.toLower();
    if (normalizedHost == QStringLiteral("0.0.0.0") || normalizedHost == QStringLiteral("::")
        || normalizedHost == QStringLiteral("localhost") || normalizedHost == QStringLiteral("127.0.0.1")
        || normalizedHost == QStringLiteral("::1") || normalizedHost.startsWith(QStringLiteral("192.0.2."))
        || normalizedHost.startsWith(QStringLiteral("198.51.100."))
        || normalizedHost.startsWith(QStringLiteral("203.0.113."))
        || normalizedHost.startsWith(QStringLiteral("2001:db8:"))) {
        if (error) *error = QStringLiteral("Local, wildcard, or documentation-only bridge endpoints are not scanned");
        return false;
    }
    probe->line = source.trimmed();
    probe->transport = transport.isEmpty() ? QStringLiteral("vanilla") : transport;
    probe->host = host;
    probe->port = port;
    probe->path = path;
    probe->webTunnel = webTunnel;
    probe->fronted = fronted;
    return true;
}

void TorBridgeScanner::scan(const QStringList& bridgeLines) {
    cancel();
    pending_.clear();
    completed_ = 0;
    reachable_ = 0;
    cancelled_ = false;
    total_ = bridgeLines.size();
    for (const QString& line : bridgeLines) {
        Probe probe;
        QString error;
        if (parseBridge(line, &probe, &error)) pending_.enqueue(probe);
        else {
            ++completed_;
            QVariantMap result{{QStringLiteral("line"), line},
                {QStringLiteral("transport"), QStringLiteral("unknown")},
                {QStringLiteral("reachable"), false}, {QStringLiteral("status"), error}};
            emit bridgeResult(result);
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
    timeout_.stop();
    socket_->abort();
    pending_.clear();
    emit finished(reachable_, total_, true);
}

void TorBridgeScanner::startNext() {
    if (!scanning_) return;
    if (pending_.isEmpty()) {
        scanning_ = false;
        emit finished(reachable_, total_, cancelled_);
        return;
    }
    socket_->abort();
    responseBuffer_.clear();
    current_ = pending_.dequeue();
    if (current_.webTunnel) {
        socket_->connectToHostEncrypted(current_.host, current_.port);
        timeout_.start(7000);
    } else {
        socket_->connectToHost(current_.host, current_.port);
        timeout_.start(2500);
    }
}

void TorBridgeScanner::completeCurrent(bool reachable, const QString& status) {
    if (!scanning_) return;
    timeout_.stop();
    ++completed_;
    if (reachable) ++reachable_;
    QVariantMap result{
        {QStringLiteral("line"), current_.line},
        {QStringLiteral("transport"), current_.transport},
        {QStringLiteral("host"), current_.host},
        {QStringLiteral("port"), current_.port},
        {QStringLiteral("reachable"), reachable},
        {QStringLiteral("status"), status}
    };
    emit bridgeResult(result);
    emit progressChanged(completed_, total_);
    QTimer::singleShot(0, this, [this] { startNext(); });
}

} // namespace coredeck
