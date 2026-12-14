#pragma once

#include <QObject>
#include <QQueue>
#include <QTimer>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QSslSocket;

namespace coredeck {

class TorBridgeScanner final : public QObject {
    Q_OBJECT
public:
    explicit TorBridgeScanner(QObject* parent = nullptr);

    Q_INVOKABLE void scan(const QStringList& bridgeLines);
    Q_INVOKABLE void cancel();
    [[nodiscard]] bool isScanning() const noexcept;

signals:
    void progressChanged(int completed, int total);
    void bridgeResult(const QVariantMap& result);
    void finished(int reachable, int total, bool cancelled);

private:
    struct Probe {
        QString line;
        QString transport;
        QString host;
        QString path;
        QString expectedWebSocketAccept;
        quint16 port{0};
        bool webTunnel{false};
        bool fronted{false};
    };

    [[nodiscard]] static bool parseBridge(const QString& line, Probe* probe, QString* error);
    void startNext();
    void completeCurrent(bool reachable, const QString& status);

    QQueue<Probe> pending_;
    QSslSocket* socket_{nullptr};
    QTimer timeout_;
    Probe current_;
    QByteArray responseBuffer_;
    int total_{0};
    int completed_{0};
    int reachable_{0};
    bool scanning_{false};
    bool cancelled_{false};
};

} // namespace coredeck
