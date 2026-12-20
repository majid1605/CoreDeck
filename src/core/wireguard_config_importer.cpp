#include "core/wireguard_config_importer.h"

#include <QAbstractSocket>
#include <QHash>
#include <QHostAddress>
#include <QStringList>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace coredeck {
namespace {

using Fields = QHash<QString, QString>;

bool parseCidr(const QString& text, QString* error)
{
    const QStringList parts = text.trimmed().split(QLatin1Char('/'));
    if (parts.isEmpty() || parts.size() > 2 || parts.first().isEmpty()) {
        if (error) *error = QStringLiteral("Invalid IP/CIDR value: %1").arg(text);
        return false;
    }
    QHostAddress address;
    if (!address.setAddress(parts.first())) {
        if (error) *error = QStringLiteral("Invalid IP address: %1").arg(text);
        return false;
    }
    if (parts.size() == 1) return true;
    bool ok = false;
    const int prefix = parts.at(1).toInt(&ok);
    const int maximum = address.protocol() == QAbstractSocket::IPv4Protocol ? 32 : 128;
    if (!ok || prefix < 0 || prefix > maximum) {
        if (error) *error = QStringLiteral("Invalid CIDR prefix: %1").arg(text);
        return false;
    }
    return true;
}

bool parseEndpoint(const QString& text, QString* host, quint16* port, QString* error)
{
    const QString value = text.trimmed();
    QString address;
    QString portText;
    const bool bracketed = value.startsWith(QLatin1Char('['));
    if (bracketed) {
        const qsizetype close = value.indexOf(QLatin1Char(']'));
        if (close <= 1 || close + 2 >= value.size() || value.at(close + 1) != QLatin1Char(':')) {
            if (error) *error = QStringLiteral("IPv6 Endpoint must use [address]:port.");
            return false;
        }
        address = value.mid(1, close - 1);
        portText = value.mid(close + 2);
    } else {
        const qsizetype colon = value.lastIndexOf(QLatin1Char(':'));
        if (colon <= 0 || value.indexOf(QLatin1Char(':')) != colon) {
            if (error) *error = QStringLiteral("Endpoint must be host:port or [IPv6]:port.");
            return false;
        }
        address = value.left(colon).trimmed();
        portText = value.mid(colon + 1).trimmed();
    }
    bool portOk = false;
    const uint parsedPort = portText.toUInt(&portOk);
    if (!portOk || parsedPort == 0 || parsedPort > 65535) {
        if (error) *error = QStringLiteral("Endpoint port must be between 1 and 65535.");
        return false;
    }
    QHostAddress ip;
    const bool isIpAddress = ip.setAddress(address);
    if (bracketed && (!isIpAddress || ip.protocol() != QAbstractSocket::IPv6Protocol)) {
        if (error) *error = QStringLiteral("Bracketed Endpoint hosts must be valid IPv6 addresses.");
        return false;
    }
    if (!isIpAddress) {
        static const QRegularExpression hostname(
            QStringLiteral("^(?=.{1,253}$)[A-Za-z0-9](?:[A-Za-z0-9.-]*[A-Za-z0-9])?$"));
        if (!hostname.match(address).hasMatch() || address.contains(QStringLiteral(".."))) {
            if (error) *error = QStringLiteral("Endpoint host is invalid: %1").arg(address);
            return false;
        }
        for (const QString& label : address.split(QLatin1Char('.'))) {
            if (label.isEmpty() || label.size() > 63 || label.startsWith(QLatin1Char('-')) ||
                label.endsWith(QLatin1Char('-'))) {
                if (error) *error = QStringLiteral("Endpoint hostname is invalid: %1").arg(address);
                return false;
            }
        }
    }
    if (host) *host = address;
    if (port) *port = static_cast<quint16>(parsedPort);
    return true;
}

bool validKey(const QString& value)
{
    const QByteArray decoded = QByteArray::fromBase64(value.trimmed().toLatin1(),
        QByteArray::AbortOnBase64DecodingErrors);
    return decoded.size() == 32 && std::any_of(decoded.cbegin(), decoded.cend(),
        [](char byte) { return byte != 0; });
}

bool parseBoolean(const QString& value, bool* result)
{
    const QString normalized = value.trimmed().toLower();
    if (normalized == QStringLiteral("true") || normalized == QStringLiteral("1")) {
        *result = true;
        return true;
    }
    if (normalized == QStringLiteral("false") || normalized == QStringLiteral("0")) {
        *result = false;
        return true;
    }
    return false;
}

bool validKeepalive(const QString& value, bool allowRange)
{
    const QStringList parts = value.trimmed().split(QLatin1Char('-'));
    if (parts.isEmpty() || parts.size() > 2 || (parts.size() == 2 && !allowRange)) return false;
    bool firstOk = false;
    const quint32 first = parts.first().toUInt(&firstOk);
    if (!firstOk) return false;
    if (parts.size() == 1) return true;
    bool lastOk = false;
    const quint32 last = parts.last().toUInt(&lastOk);
    return lastOk && last >= first;
}

bool parseSectionKey(const QString& key, const QString& section, QString* error)
{
    static const QSet<QString> interfaceKeys{
        QStringLiteral("privatekey"), QStringLiteral("address"), QStringLiteral("dns"),
        QStringLiteral("mtu"), QStringLiteral("listenport"), QStringLiteral("saveconfig"), QStringLiteral("table"),
        QStringLiteral("jc"), QStringLiteral("jmin"), QStringLiteral("jmax"),
        QStringLiteral("s1"), QStringLiteral("s2"), QStringLiteral("s3"), QStringLiteral("s4"),
        QStringLiteral("h1"), QStringLiteral("h2"), QStringLiteral("h3"), QStringLiteral("h4"),
        QStringLiteral("i1"), QStringLiteral("i2"), QStringLiteral("i3"), QStringLiteral("i4"),
        QStringLiteral("i5"), QStringLiteral("id"), QStringLiteral("ip"), QStringLiteral("ib"),
        QStringLiteral("headerprotectionkey"), QStringLiteral("contentpaddingaddition"), QStringLiteral("rekeyaftertime"),
        QStringLiteral("rekeytimeout"), QStringLiteral("rejectaftertime"),
        QStringLiteral("keepalivetimeout"), QStringLiteral("maxhandshakeattempts"),
        QStringLiteral("randomtrailers"), QStringLiteral("disablecookies")
    };
    static const QSet<QString> peerKeys{
        QStringLiteral("publickey"), QStringLiteral("presharedkey"), QStringLiteral("endpoint"),
        QStringLiteral("allowedips"), QStringLiteral("persistentkeepalive"),
        QStringLiteral("jc"), QStringLiteral("jmin"), QStringLiteral("jmax"),
        QStringLiteral("s1"), QStringLiteral("s2"), QStringLiteral("s3"), QStringLiteral("s4"),
        QStringLiteral("h1"), QStringLiteral("h2"), QStringLiteral("h3"), QStringLiteral("h4"),
        QStringLiteral("i1"), QStringLiteral("i2"), QStringLiteral("i3"), QStringLiteral("i4"), QStringLiteral("i5"),
        QStringLiteral("headerprotectionkey"), QStringLiteral("contentpaddingaddition"),
        QStringLiteral("rekeyaftertime"), QStringLiteral("rekeytimeout"), QStringLiteral("rejectaftertime"),
        QStringLiteral("keepalivetimeout"), QStringLiteral("maxhandshakeattempts"),
        QStringLiteral("randomtrailers"), QStringLiteral("disablecookies"),
        QStringLiteral("id"), QStringLiteral("ip"), QStringLiteral("ib")
    };
    const bool known = section == QStringLiteral("interface")
        ? interfaceKeys.contains(key) : peerKeys.contains(key);
    if (!known && error)
        *error = QStringLiteral("Unsupported %1 field '%2'. CoreDeck will not silently discard platform-specific commands or unknown tunnel settings.")
            .arg(section, key);
    return known;
}

QString mappedAwgKey(const QString& key)
{
    static const QHash<QString, QString> mapping{
        {QStringLiteral("headerprotectionkey"), QStringLiteral("headerProtectionKey")},
        {QStringLiteral("contentpaddingaddition"), QStringLiteral("contentPaddingAddition")},
        {QStringLiteral("rekeyaftertime"), QStringLiteral("rekeyAfterTime")},
        {QStringLiteral("rekeytimeout"), QStringLiteral("rekeyTimeout")},
        {QStringLiteral("rejectaftertime"), QStringLiteral("rejectAfterTime")},
        {QStringLiteral("keepalivetimeout"), QStringLiteral("keepaliveTimeout")},
        {QStringLiteral("maxhandshakeattempts"), QStringLiteral("maxHandshakeAttempts")},
        {QStringLiteral("randomtrailers"), QStringLiteral("randomTrailers")},
        {QStringLiteral("disablecookies"), QStringLiteral("disableCookies")}
    };
    return mapping.value(key, key);
}

} // namespace

WireGuardConfigImportResult WireGuardConfigImporter::parse(const QString& content,
                                                            const QString& sourceName,
                                                            const QString& awgVersion)
{
    WireGuardConfigImportResult result;
    const QString generation = awgVersion.trimmed().toLower();
    if (!generation.isEmpty() && generation != QStringLiteral("2.0") &&
        generation != QStringLiteral("3.x")) {
        result.error = QStringLiteral("Select Standard WireGuard, AmneziaWG 2.0 or AmneziaWG 3.x.");
        return result;
    }

    Fields interfaceFields;
    QList<Fields> peers;
    QString section;
    const QStringList lines = content.split(QLatin1Char('\n'));
    for (int lineNumber = 0; lineNumber < lines.size(); ++lineNumber) {
        QString line = lines.at(lineNumber).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';')))
            continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            const QString nextSection = line.mid(1, line.size() - 2).trimmed().toLower();
            if (nextSection == QStringLiteral("interface")) {
                if (!section.isEmpty() || !interfaceFields.isEmpty()) {
                    result.error = QStringLiteral("Line %1: exactly one [Interface] section must appear before [Peer] sections.").arg(lineNumber + 1);
                    return result;
                }
                section = nextSection;
            } else if (nextSection == QStringLiteral("peer")) {
                if (section.isEmpty()) {
                    result.error = QStringLiteral("Line %1: [Peer] appears before [Interface].").arg(lineNumber + 1);
                    return result;
                }
                section = nextSection;
                peers.append(Fields{});
            } else {
                result.error = QStringLiteral("Line %1: unsupported section [%2].").arg(lineNumber + 1).arg(nextSection);
                return result;
            }
            continue;
        }
        if (section.isEmpty()) {
            result.error = QStringLiteral("Line %1: key/value appears outside a section.").arg(lineNumber + 1);
            return result;
        }
        const qsizetype equals = line.indexOf(QLatin1Char('='));
        if (equals <= 0) {
            result.error = QStringLiteral("Line %1: expected Key = Value.").arg(lineNumber + 1);
            return result;
        }
        const QString key = line.left(equals).trimmed().toLower();
        const QString value = line.mid(equals + 1).trimmed();
        if (value.isEmpty()) {
            result.error = QStringLiteral("Line %1: '%2' has an empty value.").arg(lineNumber + 1).arg(key);
            return result;
        }
        if (!parseSectionKey(key, section, &result.error)) {
            result.error.prepend(QStringLiteral("Line %1: ").arg(lineNumber + 1));
            return result;
        }
        Fields& fields = section == QStringLiteral("interface") ? interfaceFields : peers.last();
        if (fields.contains(key)) {
            result.error = QStringLiteral("Line %1: duplicate key '%2'.").arg(lineNumber + 1).arg(key);
            return result;
        }
        fields.insert(key, value);
    }

    if (interfaceFields.isEmpty() || peers.isEmpty()) {
        result.error = QStringLiteral("The file must contain one [Interface] section and at least one [Peer] section.");
        return result;
    }
    if (!interfaceFields.contains(QStringLiteral("privatekey")) ||
        !validKey(interfaceFields.value(QStringLiteral("privatekey")))) {
        result.error = QStringLiteral("[Interface] PrivateKey must be a valid Base64-encoded 32-byte key.");
        return result;
    }
    QStringList addresses;
    for (const QString& address : interfaceFields.value(QStringLiteral("address")).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString normalized = address.trimmed();
        if (!normalized.isEmpty()) addresses.append(normalized);
    }
    if (addresses.isEmpty()) {
        result.error = QStringLiteral("[Interface] Address is required.");
        return result;
    }
    for (const QString& address : addresses) {
        if (!parseCidr(address, &result.error)) return result;
    }

    const QStringList awgKeys{
        QStringLiteral("jc"),QStringLiteral("jmin"),QStringLiteral("jmax"),
        QStringLiteral("s1"),QStringLiteral("s2"),QStringLiteral("s3"),QStringLiteral("s4"),
        QStringLiteral("h1"),QStringLiteral("h2"),QStringLiteral("h3"),QStringLiteral("h4"),
        QStringLiteral("i1"),QStringLiteral("i2"),QStringLiteral("i3"),QStringLiteral("i4"),QStringLiteral("i5"),
        QStringLiteral("headerprotectionkey"),QStringLiteral("contentpaddingaddition"),
        QStringLiteral("rekeyaftertime"),QStringLiteral("rekeytimeout"),QStringLiteral("rejectaftertime"),
        QStringLiteral("keepalivetimeout"),QStringLiteral("maxhandshakeattempts"),
        QStringLiteral("randomtrailers"),QStringLiteral("disablecookies"),
        QStringLiteral("id"),QStringLiteral("ip"),QStringLiteral("ib")
    };
    bool hasAwgFields = false;
    bool hasV3Fields = false;
    for (const QString& key : awgKeys) {
        if (interfaceFields.contains(key)) hasAwgFields = true;
        for (const Fields& peer : peers) if (peer.contains(key)) hasAwgFields = true;
    }
    for (const Fields& peer : peers) {
        if (peer.value(QStringLiteral("persistentkeepalive")).contains(QLatin1Char('-'))) {
            hasAwgFields = true;
            hasV3Fields = true;
        }
    }
    for (const QString& key : {QStringLiteral("headerprotectionkey"),QStringLiteral("contentpaddingaddition"),
                               QStringLiteral("rekeyaftertime"),QStringLiteral("rekeytimeout"),
                               QStringLiteral("rejectaftertime"),QStringLiteral("keepalivetimeout"),
                               QStringLiteral("maxhandshakeattempts"),QStringLiteral("randomtrailers"),
                               QStringLiteral("disablecookies")}) {
        if (interfaceFields.contains(key)) hasV3Fields = true;
        for (const Fields& peer : peers) if (peer.contains(key)) hasV3Fields = true;
    }
    if (hasAwgFields && generation.isEmpty()) {
        result.error = QStringLiteral("AmneziaWG fields were found. Select AWG 2.0 or 3.x explicitly before importing.");
        return result;
    }
    if (hasV3Fields && generation == QStringLiteral("2.0")) {
        result.error = QStringLiteral("The file contains AWG 3.x-only fields but 2.0 was selected.");
        return result;
    }

    if (!generation.isEmpty() && !hasAwgFields)
        result.warnings.append(QStringLiteral("No AmneziaWG-specific fields were found; this file was imported as standard WireGuard."));

    const QString baseName = sourceName.trimmed().isEmpty()
        ? QStringLiteral("Imported WireGuard") : sourceName.trimmed();
    int peerIndex = 0;
    for (const Fields& peer : peers) {
        ++peerIndex;
        const QString publicKey = peer.value(QStringLiteral("publickey"));
        if (!validKey(publicKey)) {
            result.error = QStringLiteral("[Peer %1] PublicKey must be a valid Base64-encoded 32-byte key.").arg(peerIndex);
            result.servers.clear();
            return result;
        }
        QString endpointHost;
        quint16 endpointPort = 0;
        if (!parseEndpoint(peer.value(QStringLiteral("endpoint")), &endpointHost, &endpointPort, &result.error)) {
            result.error.prepend(QStringLiteral("[Peer %1] ").arg(peerIndex));
            result.servers.clear();
            return result;
        }
        QStringList allowed;
        for (const QString& range : peer.value(QStringLiteral("allowedips")).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString normalized = range.trimmed();
            if (!normalized.isEmpty()) allowed.append(normalized);
        }
        if (allowed.isEmpty()) {
            result.error = QStringLiteral("[Peer %1] AllowedIPs is required.").arg(peerIndex);
            result.servers.clear();
            return result;
        }
        for (const QString& range : allowed) {
            if (!parseCidr(range, &result.error)) {
                result.error.prepend(QStringLiteral("[Peer %1] ").arg(peerIndex));
                result.servers.clear();
                return result;
            }
        }
        const QString psk = peer.value(QStringLiteral("presharedkey"));
        if (!psk.isEmpty() && !validKey(psk)) {
            result.error = QStringLiteral("[Peer %1] PresharedKey must be empty or a valid 32-byte Base64 key.").arg(peerIndex);
            result.servers.clear();
            return result;
        }
        QString keepalive = peer.value(QStringLiteral("persistentkeepalive"), QStringLiteral("0")).trimmed();
        if (keepalive.compare(QStringLiteral("off"), Qt::CaseInsensitive) == 0) keepalive = QStringLiteral("0");
        if (!validKeepalive(keepalive, generation == QStringLiteral("3.x"))) {
            result.error = QStringLiteral("[Peer %1] PersistentKeepalive must be a non-negative integer; an ordered range is allowed only for AWG 3.x.").arg(peerIndex);
            result.servers.clear();
            return result;
        }
        bool mtuOk = false;
        const int mtu = interfaceFields.value(QStringLiteral("mtu"), QStringLiteral("1408")).toInt(&mtuOk);
        if (!mtuOk || mtu < 576 || mtu > 9000) {
            result.error = QStringLiteral("[Interface] MTU must be between 576 and 9000.");
            result.servers.clear();
            return result;
        }

        QJsonObject settings{
            {QStringLiteral("privateKey"), interfaceFields.value(QStringLiteral("privatekey"))},
            {QStringLiteral("peerPublicKey"), publicKey},
            {QStringLiteral("localAddress"), addresses.join(QStringLiteral(", "))},
            {QStringLiteral("allowedIPs"), allowed.join(QStringLiteral(", "))},
            {QStringLiteral("keepalive"), keepalive},
            {QStringLiteral("mtu"), QString::number(mtu)}
        };
        if (!psk.isEmpty()) settings.insert(QStringLiteral("preSharedKey"), psk);
        if (!generation.isEmpty() && hasAwgFields)
            settings.insert(QStringLiteral("awgVersion"), generation);

        Fields merged = interfaceFields;
        for (auto it = peer.cbegin(); it != peer.cend(); ++it) {
            if (awgKeys.contains(it.key())) {
                if (merged.contains(it.key()) && merged.value(it.key()) != it.value()) {
                    result.error = QStringLiteral("[Peer %1] AWG field '%2' conflicts with [Interface].").arg(peerIndex).arg(it.key());
                    result.servers.clear();
                    return result;
                }
                merged.insert(it.key(), it.value());
            }
        }
        if (merged.contains(QStringLiteral("headerprotectionkey"))) {
            if (!validKey(merged.value(QStringLiteral("headerprotectionkey")))) {
                result.error = QStringLiteral("[Peer %1] HeaderProtectionKey must be a valid 32-byte Base64 key.").arg(peerIndex);
                result.servers.clear();
                return result;
            }
            for (const QString& key : {QStringLiteral("s1"), QStringLiteral("s2"),
                                       QStringLiteral("s3"), QStringLiteral("s4")}) {
                bool ok = false;
                const quint32 value = merged.value(key).toUInt(&ok);
                if (!ok || value < 12) {
                    result.error = QStringLiteral("[Peer %1] HeaderProtectionKey requires S1-S4 values of at least 12.").arg(peerIndex);
                    result.servers.clear();
                    return result;
                }
            }
        }
        const bool hasId = merged.contains(QStringLiteral("id"));
        const bool hasIp = merged.contains(QStringLiteral("ip"));
        const bool hasIb = merged.contains(QStringLiteral("ib"));
        if ((hasId || hasIp || hasIb) && !(hasId && hasIp && hasIb)) {
            result.error = QStringLiteral("[Peer %1] AWG masquerade fields Id, Ip and Ib must be supplied together.").arg(peerIndex);
            result.servers.clear();
            return result;
        }
        const bool hasRawDecoys = merged.contains(QStringLiteral("i1")) ||
            merged.contains(QStringLiteral("i2")) || merged.contains(QStringLiteral("i3")) ||
            merged.contains(QStringLiteral("i4")) || merged.contains(QStringLiteral("i5"));
        if (hasId && hasRawDecoys) {
            result.error = QStringLiteral("[Peer %1] AWG Id/Ip/Ib masquerade fields cannot be mixed with raw I1-I5 decoys.").arg(peerIndex);
            result.servers.clear();
            return result;
        }
        for (const QString& key : {QStringLiteral("jc"), QStringLiteral("jmin"), QStringLiteral("jmax"),
                                   QStringLiteral("s1"), QStringLiteral("s2"), QStringLiteral("s3"),
                                   QStringLiteral("s4"), QStringLiteral("contentpaddingaddition"),
                                   QStringLiteral("rekeyaftertime"), QStringLiteral("rekeytimeout"),
                                   QStringLiteral("rejectaftertime"), QStringLiteral("keepalivetimeout"),
                                   QStringLiteral("maxhandshakeattempts")}) {
            if (merged.contains(key) && !validKeepalive(merged.value(key), false)) {
                result.error = QStringLiteral("[Peer %1] AWG field '%2' must be a non-negative integer.").arg(peerIndex).arg(key);
                result.servers.clear();
                return result;
            }
        }
        for (const QString& key : {QStringLiteral("h1"), QStringLiteral("h2"),
                                   QStringLiteral("h3"), QStringLiteral("h4")}) {
            if (merged.contains(key) && !validKeepalive(merged.value(key), true)) {
                result.error = QStringLiteral("[Peer %1] AWG field '%2' must be an integer or an ordered range.").arg(peerIndex).arg(key);
                result.servers.clear();
                return result;
            }
        }
        if (merged.contains(QStringLiteral("jmin")) || merged.contains(QStringLiteral("jmax"))) {
            bool minOk = false;
            bool maxOk = false;
            const quint32 minimum = merged.value(QStringLiteral("jmin")).toUInt(&minOk);
            const quint32 maximum = merged.value(QStringLiteral("jmax")).toUInt(&maxOk);
            if (!minOk || !maxOk || minimum > maximum) {
                result.error = QStringLiteral("[Peer %1] Jmin and Jmax must both be present and Jmin must not exceed Jmax.").arg(peerIndex);
                result.servers.clear();
                return result;
            }
        }
        for (const QString& key : awgKeys) {
            if (!merged.contains(key)) continue;
            const QString mapped = mappedAwgKey(key);
            if (key == QStringLiteral("randomtrailers") || key == QStringLiteral("disablecookies")) {
                bool boolean = false;
                if (!parseBoolean(merged.value(key), &boolean)) {
                    result.error = QStringLiteral("AmneziaWG %1 must be true or false.").arg(key);
                    result.servers.clear();
                    return result;
                }
                settings.insert(mapped, boolean);
            } else {
                settings.insert(mapped, merged.value(key));
            }
        }

        Server server;
        server.name = peers.size() == 1 ? baseName
            : QStringLiteral("%1 — Peer %2").arg(baseName).arg(peerIndex);
        server.protocol = QStringLiteral("wireguard");
        server.address = endpointHost;
        server.port = endpointPort;
        server.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
        result.servers.append(server);
    }

    if (interfaceFields.contains(QStringLiteral("dns")))
        result.warnings.append(QStringLiteral("DNS from the file was not applied; configure DNS in the CoreDeck Profile/Instance network settings."));
    if (interfaceFields.contains(QStringLiteral("listenport")))
        result.warnings.append(QStringLiteral("ListenPort was not imported; CoreDeck manages local listener ports."));
    if (interfaceFields.contains(QStringLiteral("saveconfig")))
        result.warnings.append(QStringLiteral("SaveConfig is managed by CoreDeck and was ignored."));
    if (interfaceFields.contains(QStringLiteral("table")))
        result.warnings.append(QStringLiteral("Table is managed by CoreDeck routing policy and was not imported."));
    return result;
}

} // namespace coredeck
