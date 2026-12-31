#include "core/share_link_parser.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

namespace coredeck {
namespace {
QByteArray decodeBase64(QString value) {
    value.remove(QRegularExpression(QStringLiteral("\\s")));
    while (value.size() % 4 != 0) value.append(QLatin1Char('='));
    const QByteArray latin = value.toLatin1();
    // URL-safe alphabet first, then the standard alphabet: vmess:// and ss://
    // payloads from many exporters contain '+' and '/'.
    QByteArray decoded = QByteArray::fromBase64(latin,
        QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    if (decoded.isEmpty())
        decoded = QByteArray::fromBase64(latin,
            QByteArray::Base64Encoding | QByteArray::AbortOnBase64DecodingErrors);
    return decoded;
}
// Keys starting with '_' are CoreDeck-internal (for example the native Xray
// outbound blob). They must never be accepted from a link, subscription or
// other external text, otherwise a crafted link could replace the whole
// generated outbound and bypass validation.
bool isInternalKey(const QString& key) { return key.startsWith(QLatin1Char('_')); }
QString jsonString(const QJsonObject& object) {
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}
ShareLinkParseResult failure(const QString& reason) { return {std::nullopt, reason}; }
}
ShareLinkParseResult ShareLinkParser::parse(const QString& input, const QUuid& profileId) const {
    const QString link = input.trimmed();
    if (profileId.isNull()) return failure(QStringLiteral("A target Profile is required."));
    if (link.isEmpty()) return failure(QStringLiteral("Share link is empty."));
    if (link.startsWith(QStringLiteral("vmess://"), Qt::CaseInsensitive))
        return parseVmess(link.mid(8), profileId);
    if (link.startsWith(QStringLiteral("ss://"), Qt::CaseInsensitive))
        return parseShadowsocks(link.mid(5), profileId);
    const QUrl url(link);
    const QString scheme = url.scheme().toLower();
    QString protocol = scheme;
    if (scheme == QStringLiteral("hy2") || scheme == QStringLiteral("hysteria2"))
        protocol = QStringLiteral("hysteria2");
    else if (scheme == QStringLiteral("naive+https") || scheme == QStringLiteral("naive+quic") ||
             scheme == QStringLiteral("naive"))
        protocol = QStringLiteral("naive");
    else if (scheme == QStringLiteral("anytls"))
        protocol = QStringLiteral("anytls");
    else if (scheme == QStringLiteral("tuic"))
        protocol = QStringLiteral("tuic");
    else if (scheme == QStringLiteral("shadowtls"))
        protocol = QStringLiteral("shadowtls");
    else if (scheme == QStringLiteral("socks5") || scheme == QStringLiteral("socks5h"))
        protocol = QStringLiteral("socks");
    if (protocol != QStringLiteral("vless") && protocol != QStringLiteral("trojan") &&
        protocol != QStringLiteral("socks") && protocol != QStringLiteral("http") &&
        protocol != QStringLiteral("hysteria2") && protocol != QStringLiteral("tuic") &&
        protocol != QStringLiteral("anytls") && protocol != QStringLiteral("naive") &&
        protocol != QStringLiteral("shadowtls"))
        return failure(QStringLiteral("Unsupported share-link scheme: %1").arg(scheme));
    if (!url.isValid() || url.host().isEmpty() || url.port(-1) < 1 || url.port(-1) > 65535)
        return failure(QStringLiteral("Share link must contain a valid host and port."));
    // FullyDecoded is not supported by QUrl::userInfo/userName/password.
    // Request encoded components and decode explicitly to preserve reserved characters.
    const QString userInfo = QUrl::fromPercentEncoding(url.userInfo(QUrl::FullyEncoded).toUtf8());
    const QString userName = QUrl::fromPercentEncoding(url.userName(QUrl::FullyEncoded).toUtf8());
    const QString password = QUrl::fromPercentEncoding(url.password(QUrl::FullyEncoded).toUtf8());
    const QUrlQuery query(url);
    bool shadowVersionOk = false;
    const int shadowVersion = query.queryItemValue(QStringLiteral("version")).toInt(&shadowVersionOk);
    if (userInfo.isEmpty() && protocol != QStringLiteral("naive") &&
        !(protocol == QStringLiteral("shadowtls") && shadowVersionOk && shadowVersion == 1))
        return failure(QStringLiteral("Share link is missing its user ID or password."));
    if (protocol == QStringLiteral("naive") && userName.isEmpty())
        return failure(QStringLiteral("NaiveProxy links must include username and password."));
    Server server;
    server.profileId = profileId;
    server.protocol = protocol;
    server.address = url.host();
    server.port = static_cast<quint16>(url.port());
    server.name = url.fragment(QUrl::FullyDecoded);
    if (server.name.isEmpty()) server.name = server.address + QLatin1Char(':') + QString::number(server.port);
    QJsonObject settings;
    for (const auto& pair : query.queryItems(QUrl::FullyDecoded)) {
        if (isInternalKey(pair.first)) continue;
        settings.insert(pair.first, pair.second);
    }
    if (protocol == QStringLiteral("tuic")) {
        settings.insert(QStringLiteral("uuid"), userName);
        if (!password.isEmpty()) settings.insert(QStringLiteral("password"), password);
        if (settings.contains(QStringLiteral("congestion_control")))
            settings.insert(QStringLiteral("congestionControl"), settings.take(QStringLiteral("congestion_control")));
        if (settings.contains(QStringLiteral("udp_relay_mode")))
            settings.insert(QStringLiteral("udpRelayMode"), settings.take(QStringLiteral("udp_relay_mode")));
        if (settings.contains(QStringLiteral("allow_insecure")))
            settings.insert(QStringLiteral("allowInsecure"), settings.take(QStringLiteral("allow_insecure")).toString() == QStringLiteral("1"));
        settings.insert(QStringLiteral("security"), QStringLiteral("tls"));
    } else if (protocol == QStringLiteral("hysteria2")) {
        settings.insert(QStringLiteral("password"), userInfo);
        if (settings.contains(QStringLiteral("obfs-password")))
            settings.insert(QStringLiteral("obfsPassword"), settings.take(QStringLiteral("obfs-password")));
        if (settings.contains(QStringLiteral("obfs")))
            settings.insert(QStringLiteral("obfsType"), settings.take(QStringLiteral("obfs")));
        if (settings.contains(QStringLiteral("insecure")))
            settings.insert(QStringLiteral("allowInsecure"), settings.take(QStringLiteral("insecure")).toString() == QStringLiteral("1"));
    } else if (protocol == QStringLiteral("shadowtls")) {
        bool versionOk = false;
        const QString versionText = query.queryItemValue(QStringLiteral("version")).isEmpty()
            ? QStringLiteral("3")
            : query.queryItemValue(QStringLiteral("version"));
        const int version = versionText.toInt(&versionOk);
        if (!versionOk || version < 1 || version > 3)
            return failure(QStringLiteral("ShadowTLS version must be 1, 2, or 3."));
        settings.insert(QStringLiteral("version"), version);
        settings.insert(QStringLiteral("password"), userInfo);
        if (settings.contains(QStringLiteral("insecure")))
            settings.insert(QStringLiteral("allowInsecure"), settings.take(QStringLiteral("insecure")).toString() == QStringLiteral("1"));
    } else if (protocol == QStringLiteral("anytls")) {
        settings.insert(QStringLiteral("password"), userInfo);
        if (settings.contains(QStringLiteral("insecure")))
            settings.insert(QStringLiteral("allowInsecure"), settings.take(QStringLiteral("insecure")).toString() == QStringLiteral("1"));
    } else if (protocol == QStringLiteral("naive")) {
        settings.insert(QStringLiteral("username"), userName);
        settings.insert(QStringLiteral("password"), password);
        settings.insert(QStringLiteral("quic"), scheme == QStringLiteral("naive+quic"));
        settings.insert(QStringLiteral("security"), QStringLiteral("tls"));
    } else {
        settings.insert(QStringLiteral("user"), userName);
        if (!password.isEmpty()) settings.insert(QStringLiteral("password"), password);
    }
    // In a vless:// link a missing "security" parameter means "none" (plain
    // transport). Write that down explicitly so every core builder reads the
    // same value instead of applying its own default (sing-box used TLS).
    if (protocol == QStringLiteral("vless") && !settings.contains(QStringLiteral("security")) &&
        !settings.contains(QStringLiteral("securityType")))
        settings.insert(QStringLiteral("security"), QStringLiteral("none"));
    if (settings.contains(QStringLiteral("allowInsecure")) &&
        settings.value(QStringLiteral("allowInsecure")).isString())
        settings.insert(QStringLiteral("allowInsecure"),
                        settings.value(QStringLiteral("allowInsecure")).toString() == QStringLiteral("1") ||
                        settings.value(QStringLiteral("allowInsecure")).toString().compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0);
    server.settingsJson = jsonString(settings);
    return {server, {}};
}
ShareLinkParseResult ShareLinkParser::parseVmess(const QString& payload, const QUuid& profileId) const {
    const QByteArray decoded = decodeBase64(payload.section(QLatin1Char('#'), 0, 0));
    if (decoded.isEmpty()) return failure(QStringLiteral("VMess payload is not valid Base64."));
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(decoded, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return failure(QStringLiteral("VMess payload must decode to a JSON object."));
    QJsonObject object = document.object();
    for (const QString& key : object.keys())
        if (isInternalKey(key)) object.remove(key);
    // vmess:// JSON stores transport security in "tls" ("tls" or empty).
    // Normalize it to the "securityType" key the builders read, so a link
    // without TLS is not turned into a TLS outbound by a builder default.
    if (!object.contains(QStringLiteral("securityType"))) {
        const QString tlsValue = object.value(QStringLiteral("tls")).toString().trimmed();
        object.insert(QStringLiteral("securityType"),
                      tlsValue.isEmpty() ? QStringLiteral("none") : tlsValue);
    }
    const QString address = object.value(QStringLiteral("add")).toString();
    const int port = object.value(QStringLiteral("port")).toVariant().toInt();
    const QString id = object.value(QStringLiteral("id")).toString();
    if (address.isEmpty() || port < 1 || port > 65535 || id.isEmpty())
        return failure(QStringLiteral("VMess payload is missing a valid address, port, or ID."));
    Server server;
    server.profileId = profileId;
    server.protocol = QStringLiteral("vmess");
    server.address = address;
    server.port = static_cast<quint16>(port);
    server.name = object.value(QStringLiteral("ps")).toString();
    if (server.name.isEmpty()) server.name = address + QLatin1Char(':') + QString::number(port);
    server.settingsJson = jsonString(object);
    return {server, {}};
}
ShareLinkParseResult ShareLinkParser::parseShadowsocks(const QString& payload, const QUuid& profileId) const {
    QString body = payload;
    const QString fragment = body.section(QLatin1Char('#'), 1);
    body = body.section(QLatin1Char('#'), 0, 0);
    // A fully Base64-encoded SIP002 payload can look like a syntactically valid
    // URL host to QUrl (especially when the Base64 text contains '/'). Detect
    // that legacy form by the absence of the user-info separator before parsing.
    QUrl url;
    if (!body.contains(QLatin1Char('@'))) {
        const QByteArray decoded = decodeBase64(body);
        if (decoded.isEmpty()) return failure(QStringLiteral("Shadowsocks payload is not valid Base64 or URL form."));
        url = QUrl(QStringLiteral("ss://") + QString::fromUtf8(decoded));
    } else {
        url = QUrl(QStringLiteral("ss://") + body);
    }
    if (!url.isValid() || url.host().isEmpty() || url.port(-1) < 1 || url.port(-1) > 65535)
        return failure(QStringLiteral("Shadowsocks link must contain a valid host and port."));
    QString credentials = QUrl::fromPercentEncoding(url.userInfo().toUtf8());
    const QByteArray decodedCredentials = decodeBase64(credentials);
    if (!decodedCredentials.isEmpty()) credentials = QString::fromUtf8(decodedCredentials);
    const qsizetype separator = credentials.indexOf(QLatin1Char(':'));
    if (separator <= 0)
        return failure(QStringLiteral("Shadowsocks credentials must contain method and password."));
    Server server;
    server.profileId = profileId;
    server.protocol = QStringLiteral("shadowsocks");
    server.address = url.host();
    server.port = static_cast<quint16>(url.port());
    server.name = QUrl::fromPercentEncoding(fragment.toUtf8());
    if (server.name.isEmpty()) server.name = server.address + QLatin1Char(':') + QString::number(server.port);
    QJsonObject settings;
    settings.insert(QStringLiteral("method"), credentials.left(separator));
    settings.insert(QStringLiteral("password"), credentials.mid(separator + 1));
    server.settingsJson = jsonString(settings);
    return {server, {}};
}
QList<ShareLinkParseResult> ShareLinkParser::parseMany(const QString& text, const QUuid& profileId) const {
    QList<ShareLinkParseResult> results;
    const QStringList lines = text.split(QRegularExpression(QStringLiteral("[\\r\\n]+")), Qt::SkipEmptyParts);
    for (const auto& rawLine : lines) {
        const QString line=rawLine.trimmed();
        if(line.isEmpty()||line.startsWith(QLatin1Char('#'))||line.startsWith(QLatin1Char(';'))||line.startsWith(QStringLiteral("//")))
            continue;
        results.append(parse(line,profileId));
    }
    return results;
}
} // namespace coredeck
