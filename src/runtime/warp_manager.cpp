#include "runtime/warp_manager.h"

#include "infrastructure/storage_paths.h"

#include <QAbstractSocket>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QNetworkRequest>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>
#include <QUuid>
#include <QUrl>

#include <openssl/crypto.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/obj_mac.h>
#include <openssl/rand.h>
#include <openssl/x509.h>

#ifdef Q_OS_MACOS
#  include <Security/Security.h>
#endif

#include <memory>

#ifdef Q_OS_WIN
#  include <windows.h>
#  include <wincrypt.h>
#endif

namespace coredeck {
namespace {

constexpr auto kApiBase = "https://api.cloudflareclient.com/v0a4471";
constexpr auto kClientVersion = "a-6.35-4471";
constexpr auto kUserAgent = "WARP for Android";
constexpr int kRequestTimeoutMs = 20000;
constexpr qsizetype kMaxResponseBytes = 1024 * 1024;
constexpr int kGcmNonceSize = 12;
constexpr int kGcmTagSize = 16;

struct EcKeyDeleter { void operator()(EC_KEY* key) const { EC_KEY_free(key); } };
using EcKeyPtr = std::unique_ptr<EC_KEY, EcKeyDeleter>;
struct CipherContextDeleter { void operator()(EVP_CIPHER_CTX* context) const { EVP_CIPHER_CTX_free(context); } };
using CipherContextPtr = std::unique_ptr<EVP_CIPHER_CTX, CipherContextDeleter>;
struct ByteArrayWiper {
    QByteArray& value;
    ~ByteArrayWiper() { if (!value.isEmpty()) OPENSSL_cleanse(value.data(), static_cast<size_t>(value.size())); }
};

QString endpointHost(QString endpoint)
{
    endpoint = endpoint.trimmed();
    if (endpoint.startsWith(QLatin1Char('['))) {
        const qsizetype closing = endpoint.indexOf(QLatin1Char(']'));
        if (closing > 0) return endpoint.mid(1, closing - 1);
    }
    const qsizetype firstColon = endpoint.indexOf(QLatin1Char(':'));
    const qsizetype lastColon = endpoint.lastIndexOf(QLatin1Char(':'));
    if (firstColon >= 0 && firstColon == lastColon)
        return endpoint.left(firstColon);
    return endpoint;
}

QString jsonString(const QJsonObject& object, const QString& key)
{
    return object.value(key).toString().trimmed();
}

bool validateP256PublicKey(const QByteArray& der)
{
    if (der.isEmpty()) return false;
    const unsigned char* const begin = reinterpret_cast<const unsigned char*>(der.constData());
    const unsigned char* cursor = begin;
    EcKeyPtr key(d2i_EC_PUBKEY(nullptr, &cursor, der.size()));
    if (!key || cursor != begin + der.size()) return false;

    const EC_GROUP* group = EC_KEY_get0_group(key.get());
    if (!group || EC_GROUP_get_curve_name(group) != NID_X9_62_prime256v1)
        return false;

    // d2i_EC_PUBKEY verifies the DER structure, not that the decoded point is
    // a valid point on the selected curve. Reject malformed/off-curve points
    // before persisting or passing the peer key to the MASQUE runtime.
    return EC_KEY_check_key(key.get()) == 1;
}

bool validIpPrefix(const QString& value, QAbstractSocket::NetworkLayerProtocol expected)
{
    const QStringList parts = value.trimmed().split(QLatin1Char('/'));
    if (parts.isEmpty() || parts.size() > 2 || parts.first().isEmpty()) return false;
    QHostAddress address;
    if (!address.setAddress(parts.first()) || address.protocol() != expected) return false;
    if (parts.size() == 1) return true;
    bool ok = false;
    const int prefix = parts.at(1).toInt(&ok);
    const int maximum = expected == QAbstractSocket::IPv4Protocol ? 32 : 128;
    return ok && prefix >= 0 && prefix <= maximum;
}

} // namespace

WarpManager::WarpManager(QObject* parent)
    : WarpManager(StoragePaths::dataDirectory(), QUrl(QString::fromLatin1(kApiBase)), parent)
{
}

WarpManager::WarpManager(const QString& dataDirectory, const QUrl& apiBaseUrl, QObject* parent)
    : QObject(parent), dataDirectory_(dataDirectory), apiBaseUrl_(apiBaseUrl)
{
    loadAccount(&lastError_);
    // Redirects are disabled per request so a bearer token cannot be forwarded
    // to an unexpected redirect target.
}

QJsonObject WarpManager::loadStoredAccount(const QString& dataDirectory, QString* error)
{
    WarpManager manager(dataDirectory, QUrl(QString::fromLatin1(kApiBase)));
    if (manager.account_.isEmpty()) {
        if (error) *error = manager.lastError_.isEmpty()
            ? QStringLiteral("No WARP MASQUE device is registered in this CoreDeck data directory.")
            : manager.lastError_;
        return {};
    }
    return manager.account_;
}

QVariantMap WarpManager::status() const
{
    if (account_.isEmpty()) return {{QStringLiteral("registered"), false}};
    return {
        {QStringLiteral("registered"), true},
        {QStringLiteral("deviceId"), jsonString(account_, QStringLiteral("deviceId"))},
        {QStringLiteral("accountType"), jsonString(account_, QStringLiteral("accountType"))},
        {QStringLiteral("license"), jsonString(account_, QStringLiteral("license"))},
        {QStringLiteral("premiumData"), account_.value(QStringLiteral("premiumData")).toVariant()},
        {QStringLiteral("endpointV4"), jsonString(account_, QStringLiteral("endpointV4"))},
        {QStringLiteral("endpointV6"), jsonString(account_, QStringLiteral("endpointV6"))},
        {QStringLiteral("addressV4"), jsonString(account_, QStringLiteral("addressV4"))},
        {QStringLiteral("addressV6"), jsonString(account_, QStringLiteral("addressV6"))}
    };
}

QJsonObject WarpManager::accountSettings() const
{
    if (account_.isEmpty()) return {};
    QJsonObject settings{
        {QStringLiteral("privateKey"), jsonString(account_, QStringLiteral("privateKey"))},
        {QStringLiteral("publicKey"), jsonString(account_, QStringLiteral("endpointPublicKey"))},
        {QStringLiteral("vhttp"), QStringLiteral("auto")},
        {QStringLiteral("sni"), QStringLiteral("www.cloudflare.com")},
        {QStringLiteral("uri"), QStringLiteral("https://cloudflareaccess.com")},
        {QStringLiteral("mtu"), 1280}
    };
    const QString ipv4 = jsonString(account_, QStringLiteral("addressV4"));
    const QString ipv6 = jsonString(account_, QStringLiteral("addressV6"));
    if (!ipv4.isEmpty()) settings.insert(QStringLiteral("ip"), ipv4.contains(QLatin1Char('/')) ? ipv4 : ipv4 + QStringLiteral("/32"));
    if (!ipv6.isEmpty()) settings.insert(QStringLiteral("ipv6"), ipv6.contains(QLatin1Char('/')) ? ipv6 : ipv6 + QStringLiteral("/128"));
    return settings;
}

void WarpManager::setBusy(bool busy)
{
    if (busy_ == busy) return;
    busy_ = busy;
    emit busyChanged();
}

void WarpManager::setProxyPort(quint16 port)
{
    if (port == 0) {
        network_.setProxy(QNetworkProxy::NoProxy);
        return;
    }
    network_.setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), port));
}

void WarpManager::sendRequest(const QByteArray& method, const QString& path, const QJsonObject& body,
                              const QString& token, ReplyHandler handler)
{
    QUrl requestUrl = apiBaseUrl_;
    QString requestPath = requestUrl.path();
    if (!requestPath.endsWith(QLatin1Char('/'))) requestPath += QLatin1Char('/');
    requestPath += path;
    requestUrl.setPath(requestPath);

    // Production WARP credentials must never be sent over cleartext HTTP.
    // Permit HTTP only for literal loopback endpoints used by the local fake
    // API in unit tests; redirects remain disabled below.
    const QString scheme = requestUrl.scheme().toLower();
    const QString host = requestUrl.host().toLower();
    QHostAddress hostAddress;
    const bool loopbackHttp = scheme == QStringLiteral("http") &&
        ((hostAddress.setAddress(host) && hostAddress.isLoopback()) ||
         host == QStringLiteral("localhost"));
    if (scheme != QStringLiteral("https") && !loopbackHttp) {
        handler(0, {}, QStringLiteral(
            "WARP API requests require HTTPS; cleartext HTTP is allowed only for loopback test endpoints."));
        return;
    }
    if (host.isEmpty() || !requestUrl.userInfo().isEmpty()) {
        handler(0, {}, QStringLiteral("WARP API endpoint URL is invalid."));
        return;
    }

    QNetworkRequest request(requestUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=UTF-8"));
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setRawHeader("User-Agent", kUserAgent);
    request.setRawHeader("CF-Client-Version", kClientVersion);
    if (!token.isEmpty())
        request.setRawHeader("Authorization", QByteArrayLiteral("Bearer ") + token.toUtf8());

    QNetworkReply* reply = nullptr;
    if (method == QByteArrayLiteral("GET"))
        reply = network_.get(request);
    else if (method == QByteArrayLiteral("POST"))
        reply = network_.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    else if (method == QByteArrayLiteral("PUT"))
        reply = network_.put(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    else
        reply = network_.sendCustomRequest(request, method,
            body.isEmpty() ? QByteArray{} : QJsonDocument(body).toJson(QJsonDocument::Compact));

    auto* timeout = new QTimer(reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, reply, [reply, timeout] {
        reply->setProperty("coredeckTimedOut", true);
        timeout->stop();
        reply->abort();
    });
    timeout->start(kRequestTimeoutMs);
    connect(reply, &QNetworkReply::finished, this, [this, reply, timeout, handler = std::move(handler)]() mutable {
        timeout->stop();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray data = reply->readAll();
        QString error;
        if (reply->property("coredeckTimedOut").toBool()) {
            error = QStringLiteral("Cloudflare API request timed out after 20 seconds.");
        } else if (data.size() > kMaxResponseBytes) {
            error = QStringLiteral("Cloudflare response exceeded the 1 MiB safety limit.");
        } else if (status < 200 || status >= 300) {
            error = apiError(data, status, reply->errorString());
        } else if (reply->error() != QNetworkReply::NoError) {
            error = reply->errorString();
        }
        reply->deleteLater();
        handler(status, data, error);
    });
}

QString WarpManager::apiError(const QByteArray& body, int status, const QString& fallback) const
{
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    QStringList messages;
    for (const QJsonValue& item : root.value(QStringLiteral("errors")).toArray()) {
        const QString message = item.toObject().value(QStringLiteral("message")).toString().trimmed();
        if (!message.isEmpty()) messages.append(message);
    }
    if (!messages.isEmpty()) return messages.join(QStringLiteral("; "));
    const QString message = root.value(QStringLiteral("message")).toString().trimmed();
    if (!message.isEmpty()) return message;
    return fallback.isEmpty() ? QStringLiteral("Cloudflare API returned HTTP %1.").arg(status) : fallback;
}

bool WarpManager::generateMasqueKeyPair(QString* privateKey, QString* publicKey, QString* error) const
{
    if (!privateKey || !publicKey) return false;
    EcKeyPtr key(EC_KEY_new_by_curve_name(NID_X9_62_prime256v1));
    if (!key || EC_KEY_generate_key(key.get()) != 1) {
        if (error) *error = QStringLiteral("Unable to generate a P-256 WARP device key pair.");
        return false;
    }
    const int privateLength = i2d_ECPrivateKey(key.get(), nullptr);
    const int publicLength = i2d_EC_PUBKEY(key.get(), nullptr);
    if (privateLength <= 0 || publicLength <= 0) {
        if (error) *error = QStringLiteral("Unable to serialize the WARP device key pair.");
        return false;
    }
    QByteArray privateDer(privateLength, Qt::Uninitialized);
    QByteArray publicDer(publicLength, Qt::Uninitialized);
    unsigned char* privateCursor = reinterpret_cast<unsigned char*>(privateDer.data());
    unsigned char* publicCursor = reinterpret_cast<unsigned char*>(publicDer.data());
    if (i2d_ECPrivateKey(key.get(), &privateCursor) != privateLength ||
        i2d_EC_PUBKEY(key.get(), &publicCursor) != publicLength) {
        if (error) *error = QStringLiteral("Unable to serialize the WARP device key pair.");
        return false;
    }
    *privateKey = QString::fromLatin1(privateDer.toBase64());
    *publicKey = QString::fromLatin1(publicDer.toBase64());
    return true;
}

bool WarpManager::decodeEndpointPublicKey(const QString& input, QString* base64Der) const
{
    if (!base64Der) return false;
    QByteArray der;
    const QByteArray value = input.trimmed().toLatin1();
    if (value.startsWith("-----BEGIN")) {
        QByteArray payload;
        const QList<QByteArray> lines = value.split('\n');
        for (const QByteArray& line : lines) {
            const QByteArray trimmed = line.trimmed();
            if (trimmed.startsWith("-----BEGIN") || trimmed.startsWith("-----END") || trimmed.isEmpty())
                continue;
            payload += trimmed;
        }
        der = QByteArray::fromBase64(payload, QByteArray::AbortOnBase64DecodingErrors);
    } else {
        der = QByteArray::fromBase64(value, QByteArray::AbortOnBase64DecodingErrors);
    }
    if (!validateP256PublicKey(der)) return false;
    *base64Der = QString::fromLatin1(der.toBase64());
    return true;
}

bool WarpManager::buildAccount(const QJsonObject& response, const QString& token,
                               const QString& privateKey, QJsonObject* account, QString* error) const
{
    if (!account) return false;
    const QString id = jsonString(response, QStringLiteral("id"));
    const QJsonObject config = response.value(QStringLiteral("config")).toObject();
    const QJsonArray peers = config.value(QStringLiteral("peers")).toArray();
    const QJsonObject interfaceObject = config.value(QStringLiteral("interface")).toObject();
    const QJsonObject addresses = interfaceObject.value(QStringLiteral("addresses")).toObject();
    if (id.isEmpty() || token.isEmpty() || peers.isEmpty()) {
        if (error) *error = QStringLiteral("Cloudflare's MASQUE enrollment response is missing its device ID, token, or peer.");
        return false;
    }
    const QJsonObject peer = peers.first().toObject();
    QString endpointPublicKey;
    if (!decodeEndpointPublicKey(jsonString(peer, QStringLiteral("public_key")), &endpointPublicKey)) {
        if (error) *error = QStringLiteral("Cloudflare returned an invalid P-256 MASQUE endpoint public key.");
        return false;
    }
    const QJsonObject endpoint = peer.value(QStringLiteral("endpoint")).toObject();
    const QString endpointV4 = endpointHost(jsonString(endpoint, QStringLiteral("v4")));
    const QString endpointV6 = endpointHost(jsonString(endpoint, QStringLiteral("v6")));
    const QString addressV4 = jsonString(addresses, QStringLiteral("v4"));
    const QString addressV6 = jsonString(addresses, QStringLiteral("v6"));
    QHostAddress endpointAddress;
    const bool validEndpointV4 = !endpointV4.isEmpty() && endpointAddress.setAddress(endpointV4) &&
        endpointAddress.protocol() == QAbstractSocket::IPv4Protocol;
    endpointAddress.clear();
    const bool validEndpointV6 = !endpointV6.isEmpty() && endpointAddress.setAddress(endpointV6) &&
        endpointAddress.protocol() == QAbstractSocket::IPv6Protocol;
    const bool validAddressV4 = addressV4.isEmpty() ||
        validIpPrefix(addressV4, QAbstractSocket::IPv4Protocol);
    const bool validAddressV6 = addressV6.isEmpty() ||
        validIpPrefix(addressV6, QAbstractSocket::IPv6Protocol);
    if ((!validEndpointV4 && !validEndpointV6) || (addressV4.isEmpty() && addressV6.isEmpty()) ||
        !validAddressV4 || !validAddressV6) {
        if (error) *error = QStringLiteral("Cloudflare did not assign valid IPv4/IPv6 MASQUE endpoint and tunnel prefixes.");
        return false;
    }
    QJsonObject accountInfo = response.value(QStringLiteral("account")).toObject();
    *account = {
        {QStringLiteral("deviceId"), id},
        {QStringLiteral("token"), token},
        {QStringLiteral("privateKey"), privateKey},
        {QStringLiteral("endpointPublicKey"), endpointPublicKey},
        {QStringLiteral("endpointV4"), endpointV4},
        {QStringLiteral("endpointV6"), endpointV6},
        {QStringLiteral("addressV4"), addressV4},
        {QStringLiteral("addressV6"), addressV6},
        {QStringLiteral("accountId"), jsonString(accountInfo, QStringLiteral("id"))},
        {QStringLiteral("accountType"), jsonString(accountInfo, QStringLiteral("account_type"))},
        {QStringLiteral("license"), jsonString(accountInfo, QStringLiteral("license"))}
    };
    account->insert(QStringLiteral("premiumData"), accountInfo.value(QStringLiteral("premium_data")));
    return true;
}

void WarpManager::registerDevice(bool termsAccepted, quint16 socksProxyPort)
{
    if (!termsAccepted) {
        emit operationFinished(false, QStringLiteral("Cloudflare application terms must be accepted before registration."));
        return;
    }
    if (busy_) { emit operationFinished(false, QStringLiteral("A WARP operation is already in progress.")); return; }
    if (!account_.isEmpty()) { emit operationFinished(false, QStringLiteral("A WARP device is already registered. Remove it before registering another.")); return; }
    setBusy(true);
    lastError_.clear();
    setProxyPort(socksProxyPort);

    QByteArray placeholder(32, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char*>(placeholder.data()), static_cast<int>(placeholder.size())) != 1) {
        setBusy(false);
        lastError_ = QStringLiteral("Unable to create the temporary WARP registration key.");
        emit operationFinished(false, lastError_);
        return;
    }
    QByteArray serial(8, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char*>(serial.data()), static_cast<int>(serial.size())) != 1) {
        setBusy(false);
        lastError_ = QStringLiteral("Unable to create the temporary WARP device serial.");
        emit operationFinished(false, lastError_);
        return;
    }
    QJsonObject body{
        {QStringLiteral("key"), QString::fromLatin1(placeholder.toBase64())},
        {QStringLiteral("install_id"), QString()},
        {QStringLiteral("fcm_token"), QString()},
        {QStringLiteral("tos"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("model"), QStringLiteral("PC")},
        {QStringLiteral("serial_number"), QString::fromLatin1(serial.toHex())},
        {QStringLiteral("os_version"), QString()},
        {QStringLiteral("key_type"), QStringLiteral("curve25519")},
        {QStringLiteral("tunnel_type"), QStringLiteral("wireguard")},
        {QStringLiteral("locale"), QStringLiteral("en_US")}
    };
    sendRequest("POST", QStringLiteral("reg"), body, {}, [this](int, const QByteArray& data, const QString& requestError) {
        if (!requestError.isEmpty()) {
            lastError_ = requestError;
            setBusy(false);
            emit operationFinished(false, lastError_);
            return;
        }
        const QJsonObject created = QJsonDocument::fromJson(data).object();
        const QString deviceId = jsonString(created, QStringLiteral("id"));
        const QString token = jsonString(created, QStringLiteral("token"));
        if (deviceId.isEmpty() || token.isEmpty()) {
            lastError_ = QStringLiteral("Cloudflare registration did not return a device ID and access token.");
            setBusy(false);
            emit operationFinished(false, lastError_);
            return;
        }
        QString privateKey, publicKey, keyError;
        if (!generateMasqueKeyPair(&privateKey, &publicKey, &keyError)) {
            lastError_ = keyError;
            // Do not leave an unused device enrolled if local key generation fails.
            sendRequest("DELETE", QStringLiteral("reg/") + deviceId, {}, token,
                [this](int, const QByteArray&, const QString&) {
                    setBusy(false);
                    emit operationFinished(false, lastError_);
                });
            return;
        }
        const QJsonObject enrollBody{
            {QStringLiteral("key"), publicKey},
            {QStringLiteral("key_type"), QStringLiteral("secp256r1")},
            {QStringLiteral("tunnel_type"), QStringLiteral("masque")}
        };
        sendRequest("PATCH", QStringLiteral("reg/") + deviceId, enrollBody, token,
            [this, token, privateKey, deviceId](int, const QByteArray& enrolledData, const QString& enrollError) {
                if (!enrollError.isEmpty()) {
                    lastError_ = enrollError;
                    sendRequest("DELETE", QStringLiteral("reg/") + deviceId, {}, token,
                        [this](int, const QByteArray&, const QString&) {
                            setBusy(false);
                            emit operationFinished(false, lastError_);
                        });
                    return;
                }
                QJsonObject newAccount;
                QString accountError;
                if (!buildAccount(QJsonDocument::fromJson(enrolledData).object(), token,
                                  privateKey, &newAccount, &accountError)) {
                    lastError_ = accountError;
                    sendRequest("DELETE", QStringLiteral("reg/") + deviceId, {}, token,
                        [this](int, const QByteArray&, const QString&) {
                            setBusy(false);
                            emit operationFinished(false, lastError_);
                        });
                    return;
                }
                account_ = newAccount;
                if (!saveAccount(&accountError)) {
                    account_ = {};
                    lastError_ = accountError;
                    sendRequest("DELETE", QStringLiteral("reg/") + deviceId, {}, token,
                        [this](int, const QByteArray&, const QString&) {
                            setBusy(false);
                            emit operationFinished(false, lastError_);
                        });
                    return;
                }
                lastError_.clear();
                setBusy(false);
                emit accountChanged();
                emit operationFinished(true, QStringLiteral("Cloudflare WARP MASQUE device registered and saved securely."));
            });
    });
}

void WarpManager::refreshAccount(quint16 socksProxyPort)
{
    if (busy_) { emit operationFinished(false, QStringLiteral("A WARP operation is already in progress.")); return; }
    if (account_.isEmpty()) { emit operationFinished(false, QStringLiteral("No WARP device is registered.")); return; }
    setBusy(true);
    setProxyPort(socksProxyPort);
    refreshAccountInternal();
}

void WarpManager::refreshAccountInternal()
{
    const QString id = jsonString(account_, QStringLiteral("deviceId"));
    const QString token = jsonString(account_, QStringLiteral("token"));
    sendRequest("GET", QStringLiteral("reg/") + id + QStringLiteral("/account"), {}, token,
        [this](int, const QByteArray& data, const QString& requestError) {
            if (!requestError.isEmpty()) {
                lastError_ = requestError;
                setBusy(false);
                emit operationFinished(false, lastError_);
                return;
            }
            const QJsonObject info = QJsonDocument::fromJson(data).object();
            if (info.isEmpty()) {
                lastError_ = QStringLiteral("Cloudflare returned an empty account response.");
                setBusy(false);
                emit operationFinished(false, lastError_);
                return;
            }
            account_.insert(QStringLiteral("accountId"), jsonString(info, QStringLiteral("id")));
            account_.insert(QStringLiteral("accountType"), jsonString(info, QStringLiteral("account_type")));
            account_.insert(QStringLiteral("license"), jsonString(info, QStringLiteral("license")));
            account_.insert(QStringLiteral("premiumData"), info.value(QStringLiteral("premium_data")));
            if (!saveAccount(&lastError_)) {
                setBusy(false);
                emit operationFinished(false, lastError_);
                return;
            }
            lastError_.clear();
            setBusy(false);
            emit accountChanged();
            emit operationFinished(true, QStringLiteral("WARP account information refreshed."));
        });
}

void WarpManager::setLicense(const QString& license, quint16 socksProxyPort)
{
    const QString normalized = license.trimmed();
    if (busy_) { emit operationFinished(false, QStringLiteral("A WARP operation is already in progress.")); return; }
    if (account_.isEmpty() || normalized.isEmpty()) {
        emit operationFinished(false, QStringLiteral("Register a WARP device and enter a non-empty license key."));
        return;
    }
    setBusy(true);
    setProxyPort(socksProxyPort);
    const QString id = jsonString(account_, QStringLiteral("deviceId"));
    const QString token = jsonString(account_, QStringLiteral("token"));
    sendRequest("PUT", QStringLiteral("reg/") + id + QStringLiteral("/account"),
        {{QStringLiteral("license"), normalized}}, token,
        [this](int, const QByteArray&, const QString& requestError) {
            if (!requestError.isEmpty()) {
                lastError_ = requestError;
                setBusy(false);
                emit operationFinished(false, lastError_);
                return;
            }
            refreshAccountInternal();
        });
}

void WarpManager::removeDevice(quint16 socksProxyPort)
{
    if (busy_) { emit operationFinished(false, QStringLiteral("A WARP operation is already in progress.")); return; }
    if (account_.isEmpty()) { emit operationFinished(false, QStringLiteral("No WARP device is registered.")); return; }
    setBusy(true);
    setProxyPort(socksProxyPort);
    const QString id = jsonString(account_, QStringLiteral("deviceId"));
    const QString token = jsonString(account_, QStringLiteral("token"));
    sendRequest("DELETE", QStringLiteral("reg/") + id, {}, token,
        [this](int, const QByteArray&, const QString& requestError) {
            QString localError;
            const bool removed = removeLocalAccount(&localError);
            account_ = {};
            setBusy(false);
            emit accountChanged();
            if (!removed) {
                lastError_ = localError;
                emit operationFinished(false, QStringLiteral("Cloudflare deletion was attempted; local WARP secrets could not be removed: %1").arg(localError));
            } else if (!requestError.isEmpty()) {
                lastError_ = requestError;
                emit operationFinished(false, QStringLiteral("Local WARP secrets were removed, but Cloudflare could not confirm device deletion: %1").arg(requestError));
            } else {
                lastError_.clear();
                emit operationFinished(true, QStringLiteral("WARP device deleted from Cloudflare and local secrets removed."));
            }
        });
}

QString WarpManager::secretDirectory() const
{
    return QDir(dataDirectory_).filePath(QStringLiteral("secrets"));
}
QString WarpManager::accountFilePath() const { return QDir(secretDirectory()).filePath(QStringLiteral("warp-account.enc")); }
QString WarpManager::keyFilePath() const { return QDir(secretDirectory()).filePath(QStringLiteral("warp-account.key.dpapi")); }

bool WarpManager::loadAccount(QString* error)
{
    const QFileInfo directoryInfo(secretDirectory());
    if (directoryInfo.exists()) {
        if (directoryInfo.isSymLink() ||
            !QFile::setPermissions(secretDirectory(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
            if (error) *error = QStringLiteral("WARP secret directory is a symlink or cannot be restricted to owner-only access.");
            return false;
        }
    }
    QFile encrypted(accountFilePath());
    if (!encrypted.exists()) return true;
    QString plain = decryptAccount(error);
    if (plain.isEmpty()) return false;
    QByteArray encodedPlain = plain.toUtf8();
    OPENSSL_cleanse(plain.data(), static_cast<size_t>(plain.size()) * sizeof(QChar));
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(encodedPlain, &parseError);
    if (!encodedPlain.isEmpty()) OPENSSL_cleanse(encodedPlain.data(), static_cast<size_t>(encodedPlain.size()));
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("The encrypted WARP account file contains invalid JSON.");
        return false;
    }
    account_ = document.object();
    const QString required[] = {QStringLiteral("deviceId"),QStringLiteral("token"),QStringLiteral("privateKey"),
        QStringLiteral("endpointPublicKey"),QStringLiteral("endpointV4"),QStringLiteral("endpointV6"),
        QStringLiteral("addressV4"),QStringLiteral("addressV6")};
    for (const QString& key : required) {
        if (key == QStringLiteral("endpointV4") || key == QStringLiteral("endpointV6") ||
            key == QStringLiteral("addressV4") || key == QStringLiteral("addressV6"))
            continue;
        if (jsonString(account_, key).isEmpty()) {
            if (error) *error = QStringLiteral("The encrypted WARP account is missing %1.").arg(key);
            account_ = {};
            return false;
        }
    }
    return true;
}

bool WarpManager::saveAccount(QString* error)
{
    if (account_.isEmpty()) return false;
    QByteArray plaintext = QJsonDocument(account_).toJson(QJsonDocument::Compact);
    ByteArrayWiper wipePlaintext{plaintext};
    return encryptAccount(plaintext, error);
}

bool WarpManager::removeLocalAccount(QString* error)
{
    if (QFileInfo::exists(accountFilePath()) && !QFile::remove(accountFilePath())) {
        if (error) *error = QStringLiteral("Cannot remove the encrypted WARP account file.");
        return false;
    }
    if (!removeEncryptionKey(error))
        return false;
    if (QFileInfo::exists(keyringIdFilePath()) && !QFile::remove(keyringIdFilePath())) {
        if (error) *error = QStringLiteral("WARP secrets were removed, but the non-secret keyring identifier file could not be deleted.");
        return false;
    }
    return true;
}

QString WarpManager::keyringIdFilePath() const
{
    return QDir(secretDirectory()).filePath(QStringLiteral("warp-keyring-id"));
}

QString WarpManager::encryptionKeyId(QString* error) const
{
    const QFileInfo info(keyringIdFilePath());
    if (info.isSymLink()) {
        if (error) *error = QStringLiteral("The WARP keyring identifier must not be a symlink.");
        return {};
    }
    if (info.exists()) {
        if (!info.isFile() || info.size() > 128) {
            if (error) *error = QStringLiteral("The WARP keyring identifier file is invalid.");
            return {};
        }
        QFile file(keyringIdFilePath());
        if (!file.open(QIODevice::ReadOnly)) {
            if (error) *error = QStringLiteral("Cannot read the WARP keyring identifier.");
            return {};
        }
        const QString id = QString::fromUtf8(file.readAll()).trimmed();
        if (QUuid(id).isNull()) {
            if (error) *error = QStringLiteral("The WARP keyring identifier is malformed.");
            return {};
        }
        return QUuid(id).toString(QUuid::WithoutBraces);
    }

    // A moved Portable data directory keeps this non-secret UUID, so the
    // system-keyring entry remains addressable on the same OS user account.
    // Never invent a new identifier when ciphertext already exists: doing so
    // would orphan the old key and could make the account appear replaceable.
    if (QFileInfo::exists(accountFilePath())) {
        if (error) *error = QStringLiteral("WARP ciphertext exists but its keyring identifier is missing; refusing to replace or re-enroll the account.");
        return {};
    }
    if (!QDir().mkpath(secretDirectory())) {
        if (error) *error = QStringLiteral("Cannot create the WARP secret directory for its keyring identifier.");
        return {};
    }
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QSaveFile file(keyringIdFilePath());
    if (!file.open(QIODevice::WriteOnly) || file.write(id.toUtf8()) != id.toUtf8().size() ||
        !file.commit() || !QFile::setPermissions(keyringIdFilePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        QFile::remove(keyringIdFilePath());
        if (error) *error = QStringLiteral("Cannot securely persist the WARP keyring identifier.");
        return {};
    }
    return id;
}

bool WarpManager::loadEncryptionKey(QByteArray* key, QString* error) const
{
    if (!key) return false;
    key->clear();
#ifdef Q_OS_LINUX
    QString executable = qEnvironmentVariable("COREDECK_SECRET_TOOL_PATH").trimmed();
    if (executable.isEmpty()) executable = QStandardPaths::findExecutable(QStringLiteral("secret-tool"));
    if (executable.isEmpty()) {
        if (error) *error = QStringLiteral("WARP secrets require the Linux Secret Service (install libsecret and unlock a Secret Service provider). No local key-file fallback is permitted.");
        return false;
    }
    QProcess process;
    QString idError;
    const QString keyId = encryptionKeyId(&idError);
    if (keyId.isEmpty()) { if (error) *error = idError; return false; }
    process.start(executable, {QStringLiteral("lookup"), QStringLiteral("application"),
        QStringLiteral("org.coredeck.CoreDeck"), QStringLiteral("account"), keyId});
    if (!process.waitForStarted(3000) || !process.waitForFinished(7000)) {
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        if (error) *error = QStringLiteral("The Linux Secret Service did not respond while retrieving the WARP encryption key.");
        return false;
    }
    QByteArray output = process.readAllStandardOutput().trimmed();
    ByteArrayWiper wipeOutput{output};
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) *error = QStringLiteral("The WARP encryption key is unavailable in the Linux Secret Service; refusing to decrypt or replace the account.");
        return false;
    }
    *key = QByteArray::fromBase64(output, QByteArray::AbortOnBase64DecodingErrors);
    if (!output.isEmpty()) OPENSSL_cleanse(output.data(), static_cast<size_t>(output.size()));
#elif defined(Q_OS_MACOS)
    QString idError;
    const QString keyId = encryptionKeyId(&idError);
    if (keyId.isEmpty()) { if (error) *error = idError; return false; }
    CFStringRef service = CFStringCreateWithCString(kCFAllocatorDefault,
        "org.coredeck.CoreDeck.WARP", kCFStringEncodingUTF8);
    CFStringRef account = CFStringCreateWithCString(kCFAllocatorDefault,
        keyId.toUtf8().constData(), kCFStringEncodingUTF8);
    if (!service || !account) {
        if (service) CFRelease(service);
        if (account) CFRelease(account);
        if (error) *error = QStringLiteral("Cannot prepare the macOS Keychain lookup for WARP.");
        return false;
    }
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        CFRelease(service);
        CFRelease(account);
        if (error) *error = QStringLiteral("Cannot allocate the macOS Keychain lookup query.");
        return false;
    }
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, service);
    CFDictionarySetValue(query, kSecAttrAccount, account);
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef result = nullptr;
    const OSStatus status = SecItemCopyMatching(query, &result);
    CFRelease(query);
    CFRelease(service);
    CFRelease(account);
    if (status != errSecSuccess || !result || CFGetTypeID(result) != CFDataGetTypeID()) {
        if (result) CFRelease(result);
        if (error) *error = QStringLiteral("The macOS Keychain does not contain the WARP encryption key for this CoreDeck profile.");
        return false;
    }
    const CFDataRef data = static_cast<CFDataRef>(result);
    *key = QByteArray(reinterpret_cast<const char*>(CFDataGetBytePtr(data)),
                      static_cast<qsizetype>(CFDataGetLength(data)));
    CFRelease(result);
#elif defined(Q_OS_WIN)
    const QFileInfo info(keyFilePath());
    if (info.isSymLink() || !info.isFile() || info.size() <= 0 || info.size() > 64 * 1024) {
        if (error) *error = QStringLiteral("The DPAPI-protected WARP key file is missing, invalid, or a symlink.");
        return false;
    }
    QFile file(keyFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot read the DPAPI-protected WARP key.");
        return false;
    }
    const QByteArray protectedBytes = file.readAll();
    DATA_BLOB input{static_cast<DWORD>(protectedBytes.size()),
        reinterpret_cast<BYTE*>(const_cast<char*>(protectedBytes.constData()))};
    static const BYTE entropyBytes[] = {'C','o','r','e','D','e','c','k','-','W','A','R','P','-','v','1'};
    DATA_BLOB entropy{static_cast<DWORD>(sizeof(entropyBytes)), const_cast<BYTE*>(entropyBytes)};
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, &entropy, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        if (error) *error = QStringLiteral("Windows DPAPI could not unlock the WARP account key for this user.");
        return false;
    }
    *key = QByteArray(reinterpret_cast<const char*>(output.pbData), static_cast<qsizetype>(output.cbData));
    SecureZeroMemory(output.pbData, output.cbData);
    LocalFree(output.pbData);
#else
    if (error) *error = QStringLiteral("Secure WARP key storage is not implemented for this platform; account registration is disabled rather than storing a plaintext key.");
    return false;
#endif
    if (key->size() != 32) {
        key->fill('\0');
        key->clear();
        if (error) *error = QStringLiteral("The operating-system WARP key store returned invalid key material.");
        return false;
    }
    return true;
}

bool WarpManager::storeEncryptionKey(const QByteArray& key, QString* error) const
{
    if (key.size() != 32) {
        if (error) *error = QStringLiteral("Refusing to store an invalid WARP encryption key.");
        return false;
    }
#ifdef Q_OS_LINUX
    QString executable = qEnvironmentVariable("COREDECK_SECRET_TOOL_PATH").trimmed();
    if (executable.isEmpty()) executable = QStandardPaths::findExecutable(QStringLiteral("secret-tool"));
    if (executable.isEmpty()) {
        if (error) *error = QStringLiteral("WARP secrets require the Linux Secret Service (install libsecret and unlock a Secret Service provider). No local key-file fallback is permitted.");
        return false;
    }
    QProcess process;
    QString idError;
    const QString keyId = encryptionKeyId(&idError);
    if (keyId.isEmpty()) { if (error) *error = idError; return false; }
    process.start(executable, {QStringLiteral("store"), QStringLiteral("--label=CoreDeck WARP account key"),
        QStringLiteral("application"), QStringLiteral("org.coredeck.CoreDeck"),
        QStringLiteral("account"), keyId});
    if (!process.waitForStarted(3000)) {
        if (error) *error = QStringLiteral("Cannot start the Linux Secret Service client for WARP key storage.");
        return false;
    }
    QByteArray encodedKey = key.toBase64();
    process.write(encodedKey);
    process.write("\n");
    if (!encodedKey.isEmpty()) OPENSSL_cleanse(encodedKey.data(), static_cast<size_t>(encodedKey.size()));
    process.closeWriteChannel();
    if (!process.waitForFinished(7000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        if (error) *error = QStringLiteral("The Linux Secret Service refused to store the WARP encryption key.");
        return false;
    }
#elif defined(Q_OS_MACOS)
    QString idError;
    const QString keyId = encryptionKeyId(&idError);
    if (keyId.isEmpty()) { if (error) *error = idError; return false; }
    CFStringRef service = CFStringCreateWithCString(kCFAllocatorDefault,
        "org.coredeck.CoreDeck.WARP", kCFStringEncodingUTF8);
    CFStringRef account = CFStringCreateWithCString(kCFAllocatorDefault,
        keyId.toUtf8().constData(), kCFStringEncodingUTF8);
    CFDataRef secret = CFDataCreate(kCFAllocatorDefault,
        reinterpret_cast<const UInt8*>(key.constData()), static_cast<CFIndex>(key.size()));
    if (!service || !account || !secret) {
        if (service) CFRelease(service);
        if (account) CFRelease(account);
        if (secret) CFRelease(secret);
        if (error) *error = QStringLiteral("Cannot prepare the WARP encryption key for the macOS Keychain.");
        return false;
    }
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        CFRelease(service);
        CFRelease(account);
        CFRelease(secret);
        if (error) *error = QStringLiteral("Cannot allocate the macOS Keychain store query.");
        return false;
    }
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, service);
    CFDictionarySetValue(query, kSecAttrAccount, account);
    CFDictionarySetValue(query, kSecValueData, secret);
    CFDictionarySetValue(query, kSecAttrAccessible, kSecAttrAccessibleWhenUnlockedThisDeviceOnly);
    const OSStatus status = SecItemAdd(query, nullptr);
    CFRelease(query);
    CFRelease(service);
    CFRelease(account);
    CFRelease(secret);
    if (status != errSecSuccess) {
        if (error) *error = status == errSecDuplicateItem
            ? QStringLiteral("A WARP Keychain item already exists for this profile; refusing to overwrite it.")
            : QStringLiteral("macOS Keychain refused to store the WARP encryption key (status %1).").arg(status);
        return false;
    }
#elif defined(Q_OS_WIN)
    DATA_BLOB input{static_cast<DWORD>(key.size()),
        reinterpret_cast<BYTE*>(const_cast<char*>(key.constData()))};
    static const BYTE entropyBytes[] = {'C','o','r','e','D','e','c','k','-','W','A','R','P','-','v','1'};
    DATA_BLOB entropy{static_cast<DWORD>(sizeof(entropyBytes)), const_cast<BYTE*>(entropyBytes)};
    DATA_BLOB output{};
    if (!CryptProtectData(&input, L"CoreDeck WARP account key", &entropy, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        if (error) *error = QStringLiteral("Windows DPAPI could not protect the WARP account key.");
        return false;
    }
    const QByteArray protectedBytes(reinterpret_cast<const char*>(output.pbData),
                                    static_cast<qsizetype>(output.cbData));
    SecureZeroMemory(output.pbData, output.cbData);
    LocalFree(output.pbData);
    QSaveFile file(keyFilePath());
    if (!file.open(QIODevice::WriteOnly) || file.write(protectedBytes) != protectedBytes.size() || !file.commit() ||
        !QFile::setPermissions(keyFilePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        QFile::remove(keyFilePath());
        if (error) *error = QStringLiteral("Cannot persist the DPAPI-protected WARP key.");
        return false;
    }
#else
    if (error) *error = QStringLiteral("Secure WARP key storage is not implemented for this platform; account registration is disabled.");
    return false;
#endif
    QByteArray storedKey;
    ByteArrayWiper wipeStoredKey{storedKey};
    QString verifyError;
    if (!loadEncryptionKey(&storedKey, &verifyError) || storedKey.size() != key.size() ||
        CRYPTO_memcmp(storedKey.constData(), key.constData(), static_cast<size_t>(key.size())) != 0) {
        QString ignored;
        removeEncryptionKey(&ignored);
        if (error) *error = QStringLiteral("The operating-system secret store did not return the WARP key that CoreDeck just saved: %1")
            .arg(verifyError);
        return false;
    }
    return true;
}

bool WarpManager::removeEncryptionKey(QString* error) const
{
#ifdef Q_OS_LINUX
    QString executable = qEnvironmentVariable("COREDECK_SECRET_TOOL_PATH").trimmed();
    if (executable.isEmpty()) executable = QStandardPaths::findExecutable(QStringLiteral("secret-tool"));
    if (executable.isEmpty()) {
        if (error) *error = QStringLiteral("The WARP account file was removed, but the Linux Secret Service client is unavailable; remove the CoreDeck WARP key from the system keyring.");
        return false;
    }
    QProcess process;
    QString idError;
    const QString keyId = encryptionKeyId(&idError);
    if (keyId.isEmpty()) { if (error) *error = idError; return false; }
    process.start(executable, {QStringLiteral("clear"), QStringLiteral("application"),
        QStringLiteral("org.coredeck.CoreDeck"), QStringLiteral("account"), keyId});
    if (!process.waitForStarted(3000) || !process.waitForFinished(7000) ||
        process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        if (error) *error = QStringLiteral("The WARP encryption key could not be removed from the Linux Secret Service.");
        return false;
    }
#elif defined(Q_OS_MACOS)
    QString idError;
    const QString keyId = encryptionKeyId(&idError);
    if (keyId.isEmpty()) { if (error) *error = idError; return false; }
    CFStringRef service = CFStringCreateWithCString(kCFAllocatorDefault,
        "org.coredeck.CoreDeck.WARP", kCFStringEncodingUTF8);
    CFStringRef account = CFStringCreateWithCString(kCFAllocatorDefault,
        keyId.toUtf8().constData(), kCFStringEncodingUTF8);
    if (!service || !account) {
        if (service) CFRelease(service);
        if (account) CFRelease(account);
        if (error) *error = QStringLiteral("Cannot prepare the WARP Keychain deletion request.");
        return false;
    }
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        CFRelease(service);
        CFRelease(account);
        if (error) *error = QStringLiteral("Cannot allocate the macOS Keychain deletion query.");
        return false;
    }
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, service);
    CFDictionarySetValue(query, kSecAttrAccount, account);
    const OSStatus status = SecItemDelete(query);
    CFRelease(query);
    CFRelease(service);
    CFRelease(account);
    if (status != errSecSuccess && status != errSecItemNotFound) {
        if (error) *error = QStringLiteral("macOS Keychain refused to remove the WARP encryption key (status %1).").arg(status);
        return false;
    }
#elif defined(Q_OS_WIN)
    if (QFileInfo::exists(keyFilePath()) && !QFile::remove(keyFilePath())) {
        if (error) *error = QStringLiteral("Cannot remove the DPAPI-protected WARP key file.");
        return false;
    }
#else
    if (error) *error = QStringLiteral("Secure WARP key storage is not implemented for this platform.");
    return false;
#endif
    return true;
}

QString WarpManager::decryptAccount(QString* error) const
{
    const QFileInfo accountInfo(accountFilePath());
    if (accountInfo.isSymLink() || accountInfo.size() > kMaxResponseBytes) {
        if (error) *error = QStringLiteral("WARP account file is a symlink or exceeds the allowed size.");
        return {};
    }
    if (!QFile::setPermissions(accountFilePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        if (error) *error = QStringLiteral("Cannot restrict the WARP account file to owner-only permissions.");
        return {};
    }
    QByteArray key;
    ByteArrayWiper wipeKey{key};
    if (!loadEncryptionKey(&key, error))
        return {};
    QFile encrypted(accountFilePath());
    if (!encrypted.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("WARP encrypted account file is unreadable.");
        return {};
    }
    const QByteArray blob = encrypted.readAll();
    if (blob.size() < 4 + kGcmNonceSize + kGcmTagSize || blob.left(4) != QByteArrayLiteral("CDW1")) {
        if (error) *error = QStringLiteral("WARP encrypted account file has an invalid format.");
        return {};
    }
    const QByteArray nonce = blob.mid(4, kGcmNonceSize);
    const QByteArray tag = blob.mid(4 + kGcmNonceSize, kGcmTagSize);
    const QByteArray ciphertext = blob.mid(4 + kGcmNonceSize + kGcmTagSize);
    CipherContextPtr context(EVP_CIPHER_CTX_new());
    if (!context ||
        EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1 ||
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN, nonce.size(), nullptr) != 1 ||
        EVP_DecryptInit_ex(context.get(), nullptr, nullptr,
            reinterpret_cast<const unsigned char*>(key.constData()),
            reinterpret_cast<const unsigned char*>(nonce.constData())) != 1) {
        if (error) *error = QStringLiteral("Cannot initialize WARP secret decryption.");
        return {};
    }
    QByteArray plain(ciphertext.size() + 16, Qt::Uninitialized);
    int written = 0, finalWritten = 0;
    if (EVP_DecryptUpdate(context.get(), reinterpret_cast<unsigned char*>(plain.data()), &written,
            reinterpret_cast<const unsigned char*>(ciphertext.constData()), static_cast<int>(ciphertext.size())) != 1 ||
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, tag.size(),
            const_cast<char*>(tag.constData())) != 1 ||
        EVP_DecryptFinal_ex(context.get(), reinterpret_cast<unsigned char*>(plain.data()) + written, &finalWritten) != 1) {
        OPENSSL_cleanse(plain.data(), static_cast<size_t>(plain.size()));
        if (error) *error = QStringLiteral("WARP secret authentication failed; the encrypted account was not modified.");
        return {};
    }
    plain.resize(written + finalWritten);
    const QString decoded = QString::fromUtf8(plain);
    OPENSSL_cleanse(plain.data(), static_cast<size_t>(plain.size()));
    return decoded;
}

bool WarpManager::encryptAccount(const QByteArray& plainText, QString* error) const
{
    QDir directory;
    const QString dirPath = secretDirectory();
    if (!directory.mkpath(dirPath)) {
        if (error) *error = QStringLiteral("Cannot create WARP secret directory.");
        return false;
    }
    if (QFileInfo(dirPath).isSymLink() ||
        !QFile::setPermissions(dirPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        if (error) *error = QStringLiteral("Cannot secure the WARP secret directory.");
        return false;
    }
    if (QFileInfo(accountFilePath()).isSymLink()) {
        if (error) *error = QStringLiteral("WARP encrypted account path must not be a symlink.");
        return false;
    }
    QByteArray key;
    ByteArrayWiper wipeKey{key};
    const bool accountExists = QFileInfo::exists(accountFilePath());
    if (accountExists) {
        if (!loadEncryptionKey(&key, error))
            return false;
    } else {
        key.resize(32);
        if (RAND_bytes(reinterpret_cast<unsigned char*>(key.data()), key.size()) != 1) {
            if (error) *error = QStringLiteral("Cannot generate the WARP account encryption key.");
            return false;
        }
        if (!storeEncryptionKey(key, error)) {
            key.fill('\0');
            return false;
        }
    }
    QByteArray nonce(kGcmNonceSize, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char*>(nonce.data()), static_cast<int>(nonce.size())) != 1) {
        if (error) *error = QStringLiteral("Cannot generate a WARP encryption nonce.");
        return false;
    }
    CipherContextPtr context(EVP_CIPHER_CTX_new());
    if (!context ||
        EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1 ||
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN, nonce.size(), nullptr) != 1 ||
        EVP_EncryptInit_ex(context.get(), nullptr, nullptr,
            reinterpret_cast<const unsigned char*>(key.constData()),
            reinterpret_cast<const unsigned char*>(nonce.constData())) != 1) {
        if (error) *error = QStringLiteral("Cannot initialize WARP secret encryption.");
        return false;
    }
    QByteArray ciphertext(plainText.size() + 16, Qt::Uninitialized);
    int written = 0, finalWritten = 0;
    if (EVP_EncryptUpdate(context.get(), reinterpret_cast<unsigned char*>(ciphertext.data()), &written,
            reinterpret_cast<const unsigned char*>(plainText.constData()), static_cast<int>(plainText.size())) != 1 ||
        EVP_EncryptFinal_ex(context.get(), reinterpret_cast<unsigned char*>(ciphertext.data()) + written, &finalWritten) != 1) {
        if (error) *error = QStringLiteral("WARP secret encryption failed.");
        return false;
    }
    ciphertext.resize(written + finalWritten);
    QByteArray tag(kGcmTagSize, Qt::Uninitialized);
    if (EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, tag.size(), tag.data()) != 1) {
        if (error) *error = QStringLiteral("Cannot finalize WARP secret authentication tag.");
        return false;
    }
    const QByteArray blob = QByteArrayLiteral("CDW1") + nonce + tag + ciphertext;
    QSaveFile output(accountFilePath());
    if (!output.open(QIODevice::WriteOnly) || output.write(blob) != blob.size() || !output.commit()) {
        if (!accountExists) {
            QString ignored;
            removeEncryptionKey(&ignored);
        }
        if (error) *error = QStringLiteral("Cannot save the encrypted WARP account.");
        return false;
    }
    if (!QFile::setPermissions(accountFilePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        QFile::remove(accountFilePath());
        if (!accountExists) {
            QString ignored;
            removeEncryptionKey(&ignored);
        }
        if (error) *error = QStringLiteral("Cannot restrict the encrypted WARP account to owner-only access.");
        return false;
    }
    return true;
}

} // namespace coredeck
