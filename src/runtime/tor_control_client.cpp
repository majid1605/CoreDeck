#include "runtime/tor_control_client.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QTimer>

namespace coredeck {

TorControlClient::TorControlClient(QObject* parent)
    : QObject(parent), socket_(new QTcpSocket(this)), timeout_(new QTimer(this)) {
    timeout_->setSingleShot(true);
    connect(timeout_, &QTimer::timeout, this, [this] { fail(QStringLiteral("Tor ControlPort command timed out.")); });
    connect(socket_, &QTcpSocket::connected, this, [this] {
        QFile cookie(QDir(socket_->property("torDataDirectory").toString()).filePath(QStringLiteral("control_auth_cookie")));
        if (!cookie.open(QIODevice::ReadOnly)) {
            fail(QStringLiteral("Tor control authentication cookie is unavailable."));
            return;
        }
        const QByteArray secret = cookie.readAll();
        cookie.close();
        if (secret.isEmpty()) {
            fail(QStringLiteral("Tor control authentication cookie is empty."));
            return;
        }
        stage_ = 1;
        socket_->write(QByteArrayLiteral("AUTHENTICATE ") + secret.toHex() + QByteArrayLiteral("\r\n"));
        socket_->flush();
    });
    connect(socket_, &QTcpSocket::readyRead, this, [this] {
        buffer_.append(socket_->readAll());
        processReplies();
    });
    connect(socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (active_) fail(socket_->errorString());
    });
}

void TorControlClient::requestNewIdentity(const QString& instanceDirectory) {
    beginRequest(instanceDirectory, RequestMode::NewIdentity);
}

void TorControlClient::requestTrafficStats(const QString& instanceDirectory) {
    beginRequest(instanceDirectory, RequestMode::TrafficStats);
}

void TorControlClient::beginRequest(const QString& instanceDirectory, RequestMode mode) {
    if (active_) return;
    cancel();
    const QString dataDirectory = QDir(instanceDirectory).filePath(QStringLiteral("tor-data"));
    QFile portFile(QDir(instanceDirectory).filePath(QStringLiteral("control-port")));
    if (!portFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (mode == RequestMode::NewIdentity)
            emit finished(false, QStringLiteral("Tor ControlPort file is not available. Is Tor running?"));
        return;
    }
    const QString contents = QString::fromUtf8(portFile.readAll());
    portFile.close();
    static const QRegularExpression portPattern(QStringLiteral("(?:^|\\n)PORT=127\\.0\\.0\\.1:(\\d{1,5})"));
    const auto match = portPattern.match(contents);
    bool ok = false;
    const uint port = match.hasMatch() ? match.captured(1).toUInt(&ok) : 0;
    if (!ok || port == 0 || port > 65535) {
        if (mode == RequestMode::NewIdentity)
            emit finished(false, QStringLiteral("Tor did not publish a valid loopback ControlPort."));
        return;
    }
    socket_->setProperty("torDataDirectory", dataDirectory);
    buffer_.clear();
    trafficRead_ = 0;
    trafficWritten_ = 0;
    mode_ = mode;
    stage_ = 0;
    active_ = true;
    timeout_->start(5000);
    socket_->connectToHost(QStringLiteral("127.0.0.1"), static_cast<quint16>(port));
}

void TorControlClient::processReplies() {
    while (active_) {
        const qsizetype end = buffer_.indexOf('\n');
        if (end < 0) return;
        const QByteArray line = buffer_.left(end).trimmed();
        buffer_.remove(0, end + 1);
        if (line.startsWith("5")) {
            fail(QStringLiteral("Tor ControlPort rejected the command: %1").arg(QString::fromUtf8(line)));
            return;
        }
        if (stage_ == 1 && line.startsWith("250 ")) {
            stage_ = 2;
            if (mode_ == RequestMode::NewIdentity)
                socket_->write(QByteArrayLiteral("SIGNAL NEWNYM\r\n"));
            else
                socket_->write(QByteArrayLiteral("GETINFO traffic/read traffic/written\r\n"));
            socket_->flush();
            continue;
        }
        if (stage_ != 2 || !line.startsWith("250")) continue;

        if (mode_ == RequestMode::NewIdentity) {
            if (!line.startsWith("250 ")) continue;
            timeout_->stop();
            active_ = false;
            socket_->write(QByteArrayLiteral("QUIT\r\n"));
            socket_->disconnectFromHost();
            emit finished(true, QStringLiteral("Tor accepted NEWNYM. Existing circuits may continue until Tor replaces them."));
            return;
        }

        static const QRegularExpression readPattern(QStringLiteral("traffic/read=(\\d+)"));
        static const QRegularExpression writtenPattern(QStringLiteral("traffic/written=(\\d+)"));
        const QString text = QString::fromUtf8(line);
        const auto readMatch = readPattern.match(text);
        const auto writtenMatch = writtenPattern.match(text);
        if (readMatch.hasMatch()) trafficRead_ = readMatch.captured(1).toULongLong();
        if (writtenMatch.hasMatch()) trafficWritten_ = writtenMatch.captured(1).toULongLong();
        if (line.startsWith("250 ")) {
            timeout_->stop();
            active_ = false;
            socket_->write(QByteArrayLiteral("QUIT\r\n"));
            socket_->disconnectFromHost();
            emit trafficStatsReceived(trafficRead_, trafficWritten_);
            return;
        }
    }
}

void TorControlClient::fail(const QString& message) {
    if (!active_) return;
    const bool identityRequest = mode_ == RequestMode::NewIdentity;
    active_ = false;
    timeout_->stop();
    socket_->abort();
    if (identityRequest) emit finished(false, message);
}

void TorControlClient::cancel() {
    active_ = false;
    timeout_->stop();
    if (socket_->state() != QAbstractSocket::UnconnectedState) socket_->abort();
    buffer_.clear();
}

} // namespace coredeck
