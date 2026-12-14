#pragma once

#include <QObject>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;

namespace coredeck {

class TorBridgeSourceClient final : public QObject {
    Q_OBJECT
public:
    explicit TorBridgeSourceClient(QObject* parent = nullptr);

    Q_INVOKABLE void fetch(const QString& transport, const QString& category,
                           const QString& ipVersion);
    Q_INVOKABLE void cancel();

signals:
    void progressChanged(const QString& status);
    void sourceFetched(const QStringList& lines, const QString& source, const QString& error);

private:
    void requestMirror();
    void finishWithCacheOrError(const QString& reason);
    void fetchNextAggregate();
    [[nodiscard]] static QStringList builtInLines(const QString& transport);
    [[nodiscard]] QString fileName() const;
    [[nodiscard]] QString cachePath() const;
    [[nodiscard]] static QStringList parseLines(const QByteArray& data);

    QNetworkAccessManager* manager_{nullptr};
    QNetworkReply* reply_{nullptr};
    QString transport_;
    QString category_;
    QString ipVersion_;
    int mirrorIndex_{0};
    bool cancelled_{false};
    bool aggregateMode_{false};
    QStringList aggregateQueue_;
    QStringList aggregateLines_;
    QStringList aggregateSources_;
};

} // namespace coredeck
