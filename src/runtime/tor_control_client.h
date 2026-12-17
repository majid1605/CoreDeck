#pragma once

#include <QObject>
#include <QByteArray>
#include <QString>

class QTcpSocket;
class QTimer;

namespace coredeck {

class TorControlClient final : public QObject {
    Q_OBJECT
public:
    explicit TorControlClient(QObject* parent = nullptr);

    [[nodiscard]] bool isBusy() const noexcept { return active_; }
    Q_INVOKABLE void requestNewIdentity(const QString& instanceDirectory);
    Q_INVOKABLE void requestTrafficStats(const QString& instanceDirectory);
    Q_INVOKABLE void cancel();

signals:
    void finished(bool success, const QString& message);
    void trafficStatsReceived(quint64 bytesRead, quint64 bytesWritten);

private:
    enum class RequestMode { NewIdentity, TrafficStats };
    void beginRequest(const QString& instanceDirectory, RequestMode mode);
    void fail(const QString& message);
    void processReplies();

    QTcpSocket* socket_{nullptr};
    QTimer* timeout_{nullptr};
    QByteArray buffer_;
    quint64 trafficRead_{0};
    quint64 trafficWritten_{0};
    int stage_{0};
    RequestMode mode_{RequestMode::NewIdentity};
    bool active_{false};
};

} // namespace coredeck
