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

    Q_INVOKABLE void requestNewIdentity(const QString& instanceDirectory);
    Q_INVOKABLE void cancel();

signals:
    void finished(bool success, const QString& message);

private:
    void fail(const QString& message);
    void processReplies();

    QTcpSocket* socket_{nullptr};
    QTimer* timeout_{nullptr};
    QByteArray buffer_;
    int stage_{0};
    bool active_{false};
};

} // namespace coredeck
