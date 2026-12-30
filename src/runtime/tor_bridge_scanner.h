#pragma once

#include <QObject>
#include <QHash>
#include <QSet>
#include <QtGlobal>
#include <QQueue>
#include <QStringList>
#include <QVariantMap>
#include <QVariantList>

class QSslSocket;
class QTimer;

namespace coredeck {

class TorBridgeScanner final : public QObject {
    Q_OBJECT
public:
    explicit TorBridgeScanner(QObject* parent = nullptr,
                              bool allowPrivateTargetsForTesting = false,
                              int probeTimeoutMsForTesting = 0);

    Q_INVOKABLE void scan(const QStringList& bridgeLines);
    Q_INVOKABLE void cancel();
    [[nodiscard]] bool isScanning() const noexcept;
    [[nodiscard]] int peakConcurrentProbes() const noexcept;
    [[nodiscard]] static QStringList prioritizeForSmartConnect(
        const QVariantList& probeResults, const QStringList& fallbackLines);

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

    [[nodiscard]] static bool parseBridge(const QString& line, Probe* probe, QString* error,
                                          bool allowPrivateTargetsForTesting);
    void startNext();
    void completeProbe(QSslSocket* socket, bool reachable, const QString& status);

    QQueue<Probe> pending_;
    QHash<QSslSocket*, Probe> activeProbes_;
    // Host-name mismatches from CDN fronting are tolerated but reported as unverified.
    QSet<QSslSocket*> certificateMismatch_;
    QHash<QSslSocket*, QTimer*> timeouts_;
    QHash<QSslSocket*, QByteArray> responseBuffers_;
    QHash<QSslSocket*, qint64> probeStartedMs_;
    int total_{0};
    int completed_{0};
    int reachable_{0};
    bool scanning_{false};
    bool cancelled_{false};
    bool allowPrivateTargetsForTesting_{false};
    int probeTimeoutMsForTesting_{0};
    int peakConcurrentProbes_{0};
};

} // namespace coredeck
