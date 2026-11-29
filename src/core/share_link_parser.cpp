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
    return QByteArray::fromBase64(value.toLatin1(),
        QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
}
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
    const QString protocol = url.scheme().toLower();
    if (protocol != QStringLiteral("vless") && protocol != QStringLiteral("trojan") &&
        protocol != QStringLiteral("socks") && protocol != QStringLiteral("http"))
        return failure(QStringLiteral("Unsupported share-link scheme: %1").arg(protocol));
    if (!url.isValid() || url.host().isEmpty() || url.port(-1) < 1 || url.port(-1) > 65535)
        return failure(QStringLiteral("Share link must contain a valid host and port."));
    if (url.userName().isEmpty())
        return failure(QStringLiteral("Share link is missing its user ID or password."));
    Server server;
    server.profileId = profileId;
    server.protocol = protocol;
    server.address = url.host();
    server.port = static_cast<quint16>(url.port());
    server.name = url.fragment(QUrl::FullyDecoded);
    if (server.name.isEmpty()) server.name = server.address + QLatin1Char(':') + QString::number(server.port);
    QJsonObject settings;
    settings.insert(QStringLiteral("user"), url.userName(QUrl::FullyDecoded));
    if (!url.password().isEmpty()) settings.insert(QStringLiteral("password"), url.password(QUrl::FullyDecoded));
    const QUrlQuery query(url);
    for (const auto& pair : query.queryItems(QUrl::FullyDecoded)) settings.insert(pair.first, pair.second);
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
    const QJsonObject object = document.object();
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
    QUrl url(QStringLiteral("ss://") + body);
    if (url.host().isEmpty()) {
        const QByteArray decoded = decodeBase64(body);
        if (decoded.isEmpty()) return failure(QStringLiteral("Shadowsocks payload is not valid Base64 or URL form."));
        url = QUrl(QStringLiteral("ss://") + QString::fromUtf8(decoded));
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
    for (const auto& line : lines) results.append(parse(line, profileId));
    return results;
}
} // namespace coredeck
