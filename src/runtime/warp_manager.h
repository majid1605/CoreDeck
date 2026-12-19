#pragma once

#include <QObject>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QVariantMap>
#include <QUrl>
#include <functional>

namespace coredeck {

class WarpManager final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(bool registered READ isRegistered NOTIFY accountChanged)

public:
    explicit WarpManager(QObject* parent = nullptr);
    WarpManager(const QString& dataDirectory, const QUrl& apiBaseUrl, QObject* parent = nullptr);

    [[nodiscard]] bool isBusy() const noexcept { return busy_; }
    [[nodiscard]] bool isRegistered() const noexcept { return !account_.isEmpty(); }
    [[nodiscard]] QVariantMap status() const;
    [[nodiscard]] QJsonObject accountSettings() const;
    [[nodiscard]] QString lastError() const { return lastError_; }
    [[nodiscard]] static QJsonObject loadStoredAccount(const QString& dataDirectory, QString* error = nullptr);

    void registerDevice(bool termsAccepted, quint16 socksProxyPort = 0);
    void refreshAccount(quint16 socksProxyPort = 0);
    void setLicense(const QString& license, quint16 socksProxyPort = 0);
    void removeDevice(quint16 socksProxyPort = 0);

signals:
    void busyChanged();
    void accountChanged();
    void operationFinished(bool success, const QString& message);

private:
    using ReplyHandler = std::function<void(int, const QByteArray&, const QString&)>;

    void setBusy(bool busy);
    void setProxyPort(quint16 port);
    void sendRequest(const QByteArray& method, const QString& path, const QJsonObject& body,
                     const QString& token, ReplyHandler handler);
    void refreshAccountInternal();
    bool loadAccount(QString* error = nullptr);
    bool saveAccount(QString* error = nullptr);
    bool removeLocalAccount(QString* error = nullptr);
    bool loadEncryptionKey(QByteArray* key, QString* error) const;
    bool storeEncryptionKey(const QByteArray& key, QString* error) const;
    bool removeEncryptionKey(QString* error) const;
    [[nodiscard]] QString encryptionKeyId(QString* error = nullptr) const;
    [[nodiscard]] QString keyringIdFilePath() const;
    bool generateMasqueKeyPair(QString* privateKey, QString* publicKey, QString* error) const;
    bool buildAccount(const QJsonObject& response, const QString& token,
                      const QString& privateKey, QJsonObject* account, QString* error) const;
    bool decodeEndpointPublicKey(const QString& input, QString* base64Der) const;
    QString secretDirectory() const;
    QString accountFilePath() const;
    QString keyFilePath() const;
    QString decryptAccount(QString* error) const;
    bool encryptAccount(const QByteArray& plainText, QString* error) const;
    QString apiError(const QByteArray& body, int status, const QString& fallback) const;

    QNetworkAccessManager network_;
    QJsonObject account_;
    QString lastError_;
    bool busy_{false};
    QString dataDirectory_;
    QUrl apiBaseUrl_;
};

} // namespace coredeck
