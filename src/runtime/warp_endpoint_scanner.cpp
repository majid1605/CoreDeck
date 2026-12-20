#include "runtime/warp_endpoint_scanner.h"
#include <QSet>
#include <QTimer>
namespace coredeck {
WarpEndpointScanner::WarpEndpointScanner(QObject* parent) : QObject(parent)
{
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (currentActive_) completeCurrent(false, QStringLiteral("TCP connection timed out."));
    });
    connect(&socket_, &QTcpSocket::connected, this, [this] {
        if (currentActive_) completeCurrent(true);
    });
    connect(&socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (currentActive_) completeCurrent(false, socket_.errorString());
    });
}
void WarpEndpointScanner::setBusy(bool busy)
{
    if (busy_ == busy) return;
    busy_ = busy;
    emit busyChanged();
}
bool WarpEndpointScanner::parseCandidate(const QString& raw, quint16 defaultPort, Candidate* candidate, QString* error)
{
    if (!candidate) return false;
    const QString input = raw.trimmed();
    if (input.isEmpty()) { if (error) *error = QStringLiteral("Empty endpoint."); return false; }
    QString host;
    int port = defaultPort;
    if (input.startsWith(QLatin1Char('['))) {
        const qsizetype close = input.indexOf(QLatin1Char(']'));
        if (close < 0) { if (error) *error = QStringLiteral("IPv6 endpoint must use [address]:port notation."); return false; }
        host = input.mid(1, close - 1);
        const QString suffix = input.mid(close + 1);
        if (!suffix.isEmpty()) {
            if (!suffix.startsWith(QLatin1Char(':'))) { if (error) *error = QStringLiteral("Unexpected text after IPv6 endpoint."); return false; }
            bool ok = false; port = suffix.mid(1).toInt(&ok);
            if (!ok) { if (error) *error = QStringLiteral("Endpoint port is not a number."); return false; }
        }
    } else {
        QHostAddress direct;
        if (direct.setAddress(input)) host = input;
        else if (input.count(QLatin1Char(':')) == 1) {
            const qsizetype colon = input.lastIndexOf(QLatin1Char(':'));
            host = input.left(colon).trimmed();
            bool ok = false; port = input.mid(colon + 1).trimmed().toInt(&ok);
            if (!ok) { if (error) *error = QStringLiteral("Endpoint port is not a number."); return false; }
        } else {
            if (error) *error = QStringLiteral("Endpoint must be an IPv4 or IPv6 address; hostnames are not accepted.");
            return false;
        }
    }
    QHostAddress address;
    if (!address.setAddress(host)) {
        if (error) *error = QStringLiteral("Endpoint must be an IP address; hostnames are not accepted.");
        return false;
    }
    if (address.isNull() || address.isMulticast() || address.isBroadcast() || address.isLinkLocal()
        || address == QHostAddress::AnyIPv4 || address == QHostAddress::AnyIPv6
        || port < 1 || port > 65535) {
        if (error) *error = QStringLiteral("Endpoint must be a valid unicast IP address and port 1–65535.");
        return false;
    }
    candidate->address = address;
    candidate->host = address.toString();
    candidate->port = static_cast<quint16>(port);
    return true;
}
void WarpEndpointScanner::scan(const QStringList& endpoints, quint16 defaultPort, int timeoutMs)
{
    if (busy_) return;
    timeout_.stop(); socket_.abort(); candidates_.clear(); results_.clear(); nextCandidate_ = 0;
    timeoutMs_ = qBound(250, timeoutMs, 10000);
    QSet<QString> seen;
    const int limit = qMin(endpoints.size(), 128);
    for (int i = 0; i < limit; ++i) {
        Candidate candidate; QString error;
        if (!parseCandidate(endpoints.at(i), defaultPort, &candidate, &error)) {
            results_.append(QVariantMap{{QStringLiteral("input"), endpoints.at(i).trimmed()},
                {QStringLiteral("reachable"), false}, {QStringLiteral("latencyMs"), -1},
                {QStringLiteral("message"), error}});
            continue;
        }
        const QString key = candidate.address.toString() + QLatin1Char(':') + QString::number(candidate.port);
        if (seen.contains(key)) continue;
        seen.insert(key);
        candidate.resultIndex = results_.size();
        results_.append(QVariantMap{
            {QStringLiteral("host"), candidate.host},
            {QStringLiteral("port"), candidate.port},
            {QStringLiteral("reachable"), false},
            {QStringLiteral("usable"), !candidate.address.isLoopback()},
            {QStringLiteral("latencyMs"), -1},
            {QStringLiteral("message"), QStringLiteral("Waiting for TCP probe.")}
        });
        candidates_.append(candidate);
    }
    if (endpoints.size() > limit)
        results_.append(QVariantMap{{QStringLiteral("input"), QStringLiteral("…")},
            {QStringLiteral("reachable"), false}, {QStringLiteral("latencyMs"), -1},
            {QStringLiteral("message"), QStringLiteral("Only the first 128 endpoint entries were scanned.")}});
    emit resultsChanged();
    if (candidates_.isEmpty()) { emit scanFinished(results_); return; }
    setBusy(true);
    QTimer::singleShot(0, this, &WarpEndpointScanner::beginNext);
}
void WarpEndpointScanner::beginNext()
{
    if (!busy_) return;
    if (nextCandidate_ >= candidates_.size()) {
        setBusy(false); emit resultsChanged(); emit scanFinished(results_); return;
    }
    const Candidate candidate = candidates_.at(nextCandidate_);
    currentActive_ = true; elapsed_.start();
    socket_.connectToHost(candidate.address, candidate.port);
    timeout_.start(timeoutMs_);
}
void WarpEndpointScanner::completeCurrent(bool reachable, const QString& error)
{
    if (!currentActive_) return;
    currentActive_ = false; timeout_.stop();
    const Candidate candidate = candidates_.at(nextCandidate_);
    results_[candidate.resultIndex] = QVariantMap{
        {QStringLiteral("host"), candidate.host}, {QStringLiteral("port"), candidate.port},
        {QStringLiteral("reachable"), reachable}, {QStringLiteral("usable"), !candidate.address.isLoopback()},
        {QStringLiteral("latencyMs"), reachable ? elapsed_.elapsed() : -1},
        {QStringLiteral("message"), reachable ? QStringLiteral("TCP connection established.")
            : (error.isEmpty() ? QStringLiteral("TCP connection failed.") : error)}
    };
    ++nextCandidate_; socket_.abort(); emit resultsChanged();
    QTimer::singleShot(0, this, &WarpEndpointScanner::beginNext);
}
void WarpEndpointScanner::cancel()
{
    if (!busy_) return;
    currentActive_ = false; timeout_.stop(); socket_.abort(); setBusy(false);
    for (int i = nextCandidate_; i < candidates_.size(); ++i) {
        const Candidate& candidate = candidates_.at(i);
        results_[candidate.resultIndex] = QVariantMap{
            {QStringLiteral("host"), candidate.host}, {QStringLiteral("port"), candidate.port},
            {QStringLiteral("reachable"), false}, {QStringLiteral("usable"), !candidate.address.isLoopback()},
            {QStringLiteral("latencyMs"), -1},
            {QStringLiteral("message"), QStringLiteral("Cancelled before TCP probe.")}
        };
    }
    results_.append(QVariantMap{{QStringLiteral("input"), QStringLiteral("Scan cancelled")},
        {QStringLiteral("reachable"), false}, {QStringLiteral("latencyMs"), -1},
        {QStringLiteral("message"), QStringLiteral("Scan cancelled; remaining endpoints were not tested.")}});
    emit resultsChanged(); emit scanFinished(results_);
}
} // namespace coredeck
