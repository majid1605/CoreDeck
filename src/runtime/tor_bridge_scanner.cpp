#include "runtime/tor_bridge_scanner.h"

#include <QRegularExpression>
#include <QUrl>
#include <QTcpSocket>

namespace coredeck {

TorBridgeScanner::TorBridgeScanner(QObject* parent)
    : QObject(parent), socket_(new QTcpSocket(this)) {
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (socket_->state() != QAbstractSocket::UnconnectedState)
            socket_->abort();
        completeCurrent(false, QStringLiteral("Connection timed out"));
    });
    connect(socket_, &QTcpSocket::connected, this, [this] {
        timeout_.stop();
        completeCurrent(true);
        socket_->disconnectFromHost();
    });
    connect(socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!scanning_ || timeout_.isActive() == false) return;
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
        if (candidate == QStringLiteral("obfs4") || candidate == QStringLiteral("snowflake")
            || candidate == QStringLiteral("webtunnel") || candidate == QStringLiteral("meek_lite")
            || candidate == QStringLiteral("conjure") || candidate == QStringLiteral("dnstt")) {
            transport = candidate;
            line = line.mid(firstSpace + 1).trimmed();
        }
    }

    QString host;
    quint16 port = 0;
    if (transport == QStringLiteral("snowflake") || transport == QStringLiteral("meek_lite")
        || transport == QStringLiteral("webtunnel")) {
        const QRegularExpression urlPattern(QStringLiteral("(?:url|front)=([^\\s]+)"));
        const auto match = urlPattern.match(line);
        if (match.hasMatch()) {
            const QUrl url(match.captured(1));
            host = url.host();
            port = static_cast<quint16>(url.port(443));
        }
        if (host.isEmpty()) {
            const QRegularExpression frontPattern(QStringLiteral("(?:front|front_domain)=([^\\s]+)"));
            const auto front = frontPattern.match(line);
            if (front.hasMatch()) { host = front.captured(1); port = 443; }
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
    if (host == QStringLiteral("0.0.0.0") || host == QStringLiteral("::")
        || host == QStringLiteral("localhost") || host == QStringLiteral("127.0.0.1")
        || host == QStringLiteral("::1")) {
        if (error) *error = QStringLiteral("Local or wildcard bridge endpoints are not scanned");
        return false;
    }
    probe->line = source.trimmed();
    probe->transport = transport.isEmpty() ? QStringLiteral("vanilla") : transport;
    probe->host = host;
    probe->port = port;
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
    current_ = pending_.dequeue();
    socket_->connectToHost(current_.host, current_.port);
    timeout_.start(2500);
}

void TorBridgeScanner::completeCurrent(bool reachable, const QString& error) {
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
        {QStringLiteral("status"), reachable ? QStringLiteral("TCP reachable") : error}
    };
    emit bridgeResult(result);
    emit progressChanged(completed_, total_);
    QTimer::singleShot(0, this, [this] { startNext(); });
}

} // namespace coredeck
