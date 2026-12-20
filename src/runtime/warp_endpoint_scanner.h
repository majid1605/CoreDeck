#pragma once
#include <QObject>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QList>
#include <QStringList>
#include <QVariantMap>
#include <QTcpSocket>
#include <QTimer>
#include <QVariantList>
namespace coredeck {
class WarpEndpointScanner final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
public:
    explicit WarpEndpointScanner(QObject* parent = nullptr);
    [[nodiscard]] bool isBusy() const noexcept { return busy_; }
    [[nodiscard]] QVariantList results() const { return results_; }
    // TCP reachability is only a preliminary check, not proof of a MASQUE tunnel.
    void scan(const QStringList& endpoints, quint16 defaultPort = 443, int timeoutMs = 1800);
    void cancel();
signals:
    void busyChanged();
    void resultsChanged();
    void scanFinished(const QVariantList& results);
private:
    struct Candidate { QHostAddress address; QString host; quint16 port{443}; int resultIndex{-1}; };
    static bool parseCandidate(const QString& input, quint16 defaultPort, Candidate* candidate, QString* error);
    void beginNext();
    void completeCurrent(bool reachable, const QString& error = {});
    void setBusy(bool busy);
    QTcpSocket socket_;
    QTimer timeout_;
    QElapsedTimer elapsed_;
    QList<Candidate> candidates_;
    QVariantList results_;
    int nextCandidate_{0};
    int timeoutMs_{1800};
    bool busy_{false};
    bool currentActive_{false};
};
} // namespace coredeck
