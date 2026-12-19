#include "domain/dns_policy.h"

#include <QHostAddress>
#include <QHash>
#include <QAbstractSocket>
#include <QSet>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>

namespace coredeck {
namespace {

struct Server {
    QString tag;
    QString type;
    QString host;
    quint16 port{0};
    QString path;
    QString detour;
    QString addressResolver;
    QStringList domains;
    QJsonObject sourceObject;
    bool insecure{false};
    bool skipFallback{false};
    bool explicitTag{false};
};

struct Rule {
    QStringList domain;
    QStringList domainSuffix;
    QStringList domainKeyword;
    QStringList domainRegex;
    QStringList ipCidr;
    QString server;
};

QString normalizedStrategy(const QString& value)
{
    const QString strategy = value.trimmed().toLower();
    if (strategy.isEmpty() || strategy == QStringLiteral("auto") ||
        strategy == QStringLiteral("as_is")) return QStringLiteral("as_is");
    if (strategy == QStringLiteral("prefer_ipv4")) return strategy;
    if (strategy == QStringLiteral("prefer_ipv6")) return strategy;
    if (strategy == QStringLiteral("ipv4_only")) return strategy;
    if (strategy == QStringLiteral("ipv6_only")) return strategy;
    return {};
}

bool validDomain(const QString& value)
{
    if (value.isEmpty() || value.size() > 253 || value.contains(QRegularExpression(QStringLiteral("\\s"))))
        return false;
    if (value.startsWith(QStringLiteral("geosite:"))) {
        static const QRegularExpression geoSitePattern(QStringLiteral("^geosite:[A-Za-z0-9_-]{1,64}$"));
        return geoSitePattern.match(value).hasMatch();
    }
    const QString candidate = value.startsWith(QStringLiteral("full:")) ? value.mid(5)
        : value.startsWith(QStringLiteral("domain:")) ? value.mid(7)
        : value.startsWith(QStringLiteral("keyword:")) ? value.mid(8)
        : value.startsWith(QStringLiteral("regexp:")) ? value.mid(7) : value;
    if (candidate.isEmpty()) return false;
    if (value.startsWith(QStringLiteral("regexp:"))) {
        QRegularExpression expression(candidate);
        return expression.isValid();
    }
    if (candidate.startsWith(QLatin1Char('.')) || candidate.endsWith(QLatin1Char('.'))) return false;
    static const QRegularExpression domainPattern(
        QStringLiteral("^(?:[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)(?:\\.(?:[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?))*$"));
    QHostAddress ip;
    return domainPattern.match(candidate).hasMatch() || ip.setAddress(candidate);
}

bool validCidr(const QString& value)
{
    const QStringList parts = value.split(QLatin1Char('/'));
    if (parts.isEmpty() || parts.size() > 2) return false;
    QHostAddress address;
    if (!address.setAddress(parts.first())) return false;
    if (parts.size() == 1) return true;
    bool ok = false;
    const int prefix = parts.at(1).toInt(&ok);
    const int maximum = address.protocol() == QAbstractSocket::IPv4Protocol ? 32 : 128;
    return ok && prefix >= 0 && prefix <= maximum;
}

bool parseAddress(const QString& input, Server* server, QString* error)
{
    const QString value = input.trimmed();
    if (value.compare(QStringLiteral("local"), Qt::CaseInsensitive) == 0) {
        server->type = QStringLiteral("local");
        return true;
    }

    QUrl url(value);
    if (!url.isValid() || url.host().isEmpty()) {
        // Bare IP/hostname remains the legacy UDP form.
        if (value.contains(QStringLiteral("://"))) {
            if (error) *error = QStringLiteral("Invalid DNS server URL: %1").arg(value);
            return false;
        }
        server->type = QStringLiteral("udp");
        server->host = value;
        server->port = 53;
    } else {
        if (!url.userInfo().isEmpty() || !url.query().isEmpty() || !url.fragment().isEmpty()) {
            if (error) *error = QStringLiteral("DNS server URLs must not contain credentials, query strings, or fragments.");
            return false;
        }
        const QString scheme = url.scheme().toLower();
        if (scheme == QStringLiteral("udp") || scheme == QStringLiteral("tcp") ||
            scheme == QStringLiteral("tls") || scheme == QStringLiteral("https")) {
            server->type = scheme;
        } else {
            if (error) *error = QStringLiteral("Unsupported DNS transport '%1'; use udp, tcp, tls, https, or local.").arg(scheme);
            return false;
        }
        server->host = url.host();
        const int parsedPort = url.port(
            scheme == QStringLiteral("tls") ? 853 :
            scheme == QStringLiteral("https") ? 443 : 53);
        if (parsedPort < 1 || parsedPort > 65535) {
            if (error) *error = QStringLiteral("DNS server port must be between 1 and 65535.");
            return false;
        }
        server->port = static_cast<quint16>(parsedPort);
        server->path = url.path();
        if (server->type == QStringLiteral("https") && server->path.isEmpty())
            server->path = QStringLiteral("/dns-query");
        if (server->type != QStringLiteral("https") && !url.path().isEmpty() && url.path() != QStringLiteral("/")) {
            if (error) *error = QStringLiteral("DNS server paths are supported only for HTTPS DNS.");
            return false;
        }
    }

    QHostAddress address;
    const bool isIp = address.setAddress(server->host);
    static const QRegularExpression hostnamePattern(
        QStringLiteral("^(?=.{1,253}$)(?:[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)(?:\\.(?:[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?))*\\.?$"));
    if (!isIp && !hostnamePattern.match(server->host).hasMatch()) {
        if (error) *error = QStringLiteral("DNS server host is not a valid IP address or hostname: %1").arg(server->host);
        return false;
    }
    if (server->port == 0) {
        if (error) *error = QStringLiteral("DNS server port must be between 1 and 65535.");
        return false;
    }
    return true;
}

bool readStringArray(const QJsonValue& value, QStringList* output, const QString& field,
                     bool domainValues, QString* error)
{
    if (!value.isUndefined() && !value.isArray()) {
        if (error) *error = QStringLiteral("DNS '%1' must be an array of strings.").arg(field);
        return false;
    }
    if (value.toArray().size() > 128) {
        if (error) *error = QStringLiteral("DNS '%1' exceeds the 128-entry limit.").arg(field);
        return false;
    }
    for (const QJsonValue& item : value.toArray()) {
        if (!item.isString()) {
            if (error) *error = QStringLiteral("DNS '%1' contains a non-string value.").arg(field);
            return false;
        }
        const QString entry = item.toString().trimmed();
        const bool validEntry = field == QStringLiteral("domainRegex")
            ? QRegularExpression(entry).isValid()
            : (domainValues ? validDomain(entry) : validCidr(entry));
        if (entry.isEmpty() || !validEntry) {
            if (error) *error = QStringLiteral("DNS '%1' contains an invalid entry: %2").arg(field, entry);
            return false;
        }
        output->append(entry);
    }
    return true;
}

bool parseRule(const QJsonValue& value, const QSet<QString>& tags, Rule* rule, QString* error)
{
    if (!value.isObject()) {
        if (error) *error = QStringLiteral("Every DNS rule must be an object.");
        return false;
    }
    const QJsonObject object = value.toObject();
    if (!readStringArray(object.value(QStringLiteral("domain")), &rule->domain, QStringLiteral("domain"), true, error) ||
        !readStringArray(object.value(QStringLiteral("domainSuffix")), &rule->domainSuffix, QStringLiteral("domainSuffix"), true, error) ||
        !readStringArray(object.value(QStringLiteral("domainKeyword")), &rule->domainKeyword, QStringLiteral("domainKeyword"), true, error) ||
        !readStringArray(object.value(QStringLiteral("domainRegex")), &rule->domainRegex, QStringLiteral("domainRegex"), true, error) ||
        !readStringArray(object.value(QStringLiteral("ipCidr")), &rule->ipCidr, QStringLiteral("ipCidr"), false, error))
        return false;
    rule->server = object.value(QStringLiteral("server")).toString().trimmed();
    if (rule->domain.isEmpty() && rule->domainSuffix.isEmpty() && rule->domainKeyword.isEmpty() &&
        rule->domainRegex.isEmpty() && rule->ipCidr.isEmpty()) {
        if (error) *error = QStringLiteral("A DNS rule must contain at least one domain or IP matcher.");
        return false;
    }
    if (!tags.contains(rule->server)) {
        if (error) *error = QStringLiteral("DNS rule references an unknown server tag: %1").arg(rule->server);
        return false;
    }
    return true;
}

} // namespace

DnsPolicyResult DnsPolicy::build(const QString& json)
{
    DnsPolicyResult result;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(
        json.trimmed().isEmpty() ? QByteArrayLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})") : json.toUtf8(),
        &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        result.error = QStringLiteral("DNS policy must be a valid JSON object: %1").arg(parseError.errorString());
        return result;
    }

    const QJsonObject root = document.object();
    if (root.contains(QStringLiteral("strategy")) && !root.value(QStringLiteral("strategy")).isString()) {
        result.error = QStringLiteral("DNS strategy must be a string.");
        return result;
    }
    if (root.contains(QStringLiteral("final")) && !root.value(QStringLiteral("final")).isString()) {
        result.error = QStringLiteral("DNS final must be a server tag string.");
        return result;
    }
    if (root.contains(QStringLiteral("queryStrategy")) && !root.value(QStringLiteral("queryStrategy")).isString()) {
        result.error = QStringLiteral("Legacy Xray queryStrategy must be a string.");
        return result;
    }
    if (root.contains(QStringLiteral("tag")) && !root.value(QStringLiteral("tag")).isString()) {
        result.error = QStringLiteral("Legacy Xray DNS module tag must be a string.");
        return result;
    }
    for (const QString& key : {QStringLiteral("disableCache"), QStringLiteral("independentCache")}) {
        if (root.contains(key) && !root.value(key).isBool()) {
            result.error = QStringLiteral("DNS '%1' must be a boolean.").arg(key);
            return result;
        }
    }
    if (root.contains(QStringLiteral("queryStrategy"))) {
        const QString legacy = root.value(QStringLiteral("queryStrategy")).toString();
        if (legacy != QStringLiteral("UseIP") && legacy != QStringLiteral("UseIPv4") &&
            legacy != QStringLiteral("UseIPv6") && legacy != QStringLiteral("AsIs")) {
            result.error = QStringLiteral("Unsupported legacy Xray queryStrategy: %1").arg(legacy);
            return result;
        }
    }
    QString strategyInput = root.value(QStringLiteral("strategy")).toString();
    if (strategyInput.isEmpty()) {
        const QString legacyStrategy = root.value(QStringLiteral("queryStrategy")).toString();
        strategyInput = legacyStrategy == QStringLiteral("UseIPv4") ? QStringLiteral("ipv4_only")
            : legacyStrategy == QStringLiteral("UseIPv6") ? QStringLiteral("ipv6_only")
            : (legacyStrategy == QStringLiteral("UseIP") || legacyStrategy == QStringLiteral("AsIs"))
                ? QStringLiteral("as_is") : QString();
    }
    const QString strategy = normalizedStrategy(strategyInput);
    if (strategy.isEmpty()) {
        result.error = QStringLiteral("DNS strategy must be auto, as_is, prefer_ipv4, prefer_ipv6, ipv4_only, or ipv6_only.");
        return result;
    }
    if (root.contains(QStringLiteral("hosts")) && !root.value(QStringLiteral("hosts")).isObject()) {
        result.error = QStringLiteral("Legacy Xray DNS hosts must be a JSON object.");
        return result;
    }
    if (root.value(QStringLiteral("hosts")).isObject() && !root.value(QStringLiteral("hosts")).toObject().isEmpty())
        result.singBoxError = QStringLiteral("Static Xray DNS hosts overrides are not yet portable to sing-box; select Xray or remove the hosts map.");
    if (root.value(QStringLiteral("independentCache")).toBool(false))
        result.xrayError = QStringLiteral("Independent DNS cache is supported by sing-box only.");
    if (root.value(QStringLiteral("tag")).isString() && !root.value(QStringLiteral("tag")).toString().trimmed().isEmpty())
        result.singBoxError = QStringLiteral("Xray DNS module tags are not part of the sing-box DNS policy; remove the legacy tag or select Xray.");
    for (const QString& key : {QStringLiteral("disableFallback"), QStringLiteral("disableFallbackIfMatch"),
                               QStringLiteral("clientIp")}) {
        if (root.contains(key))
            result.singBoxError = QStringLiteral("Xray DNS field '%1' has no equivalent in the portable sing-box DNS policy.")
                .arg(key);
    }
    const QJsonValue serverValue = root.value(QStringLiteral("servers"));
    if (!serverValue.isUndefined() && !serverValue.isArray()) {
        result.error = QStringLiteral("DNS servers must be an array.");
        return result;
    }
    if (serverValue.toArray().isEmpty()) {
        if (root.value(QStringLiteral("hosts")).isObject() &&
            !root.value(QStringLiteral("hosts")).toObject().isEmpty()) {
            if (root.contains(QStringLiteral("final")) || root.contains(QStringLiteral("rules"))) {
                result.error = QStringLiteral("A hosts-only Xray DNS policy cannot declare final or resolver-selection rules without DNS servers.");
                return result;
            }
            result.singBoxError = QStringLiteral("Xray hosts-only DNS configuration has no portable sing-box equivalent; select Xray or add explicit DNS servers.");
            if (root.value(QStringLiteral("independentCache")).toBool(false))
                result.xrayError = QStringLiteral("Independent DNS cache is supported by sing-box only.");
            if (strategy == QStringLiteral("prefer_ipv4") || strategy == QStringLiteral("prefer_ipv6"))
                result.xrayError = QStringLiteral("Xray supports AsIs, IPv4-only or IPv6-only DNS strategies, but not preference semantics.");
            QJsonObject xrayDns = root;
            xrayDns.remove(QStringLiteral("strategy"));
            xrayDns.remove(QStringLiteral("final"));
            xrayDns.remove(QStringLiteral("rules"));
            xrayDns.remove(QStringLiteral("independentCache"));
            if (root.contains(QStringLiteral("strategy"))) {
                const QString queryStrategy = strategy == QStringLiteral("as_is") ? QStringLiteral("AsIs")
                    : strategy == QStringLiteral("ipv4_only") ? QStringLiteral("UseIPv4")
                    : QStringLiteral("UseIPv6");
                xrayDns.insert(QStringLiteral("queryStrategy"), queryStrategy);
            }
            result.ok = true;
            if (result.xrayError.isEmpty()) result.xray = xrayDns;
            return result;
        }
        result.error = QStringLiteral("DNS policy requires between 1 and 8 servers.");
        return result;
    }
    if (serverValue.toArray().size() > 8) {
        result.error = QStringLiteral("DNS policy supports at most 8 servers.");
        return result;
    }

    QVector<Server> servers;
    QSet<QString> tags;
    int index = 0;
    for (const QJsonValue& item : serverValue.toArray()) {
        Server server;
        if (item.isString()) {
            server.tag = QStringLiteral("dns-%1").arg(index + 1);
            if (!parseAddress(item.toString(), &server, &result.error)) return result;
        } else if (item.isObject()) {
            const QJsonObject object = item.toObject();
            server.sourceObject = object;
            for (const QString& key : {QStringLiteral("tag"), QStringLiteral("address"),
                                       QStringLiteral("detour"), QStringLiteral("addressResolver")}) {
                if (object.contains(key) && !object.value(key).isString()) {
                    result.error = QStringLiteral("DNS server '%1' must be a string.").arg(key);
                    return result;
                }
            }
            for (const QString& key : {QStringLiteral("skipFallback"), QStringLiteral("insecure")}) {
                if (object.contains(key) && !object.value(key).isBool()) {
                    result.error = QStringLiteral("DNS server '%1' must be a boolean.").arg(key);
                    return result;
                }
            }
            server.tag = object.value(QStringLiteral("tag")).toString().trimmed();
            server.explicitTag = !server.tag.isEmpty();
            if (server.tag.isEmpty()) server.tag = QStringLiteral("dns-%1").arg(index + 1);
            if (!parseAddress(object.value(QStringLiteral("address")).toString(), &server, &result.error))
                return result;
            if (object.contains(QStringLiteral("port"))) {
                if (server.type == QStringLiteral("local")) {
                    result.error = QStringLiteral("The local DNS server does not accept a port.");
                    return result;
                }
                if (!object.value(QStringLiteral("port")).isDouble()) {
                    result.error = QStringLiteral("DNS server port must be an integer.");
                    return result;
                }
                const int port = object.value(QStringLiteral("port")).toInt(-1);
                if (port < 1 || port > 65535) {
                    result.error = QStringLiteral("DNS server object port must be between 1 and 65535.");
                    return result;
                }
                server.port = static_cast<quint16>(port);
            }
            server.skipFallback = object.value(QStringLiteral("skipFallback")).toBool(false);
            if (server.skipFallback)
                result.singBoxError = QStringLiteral("Xray's per-server skipFallback option has no equivalent in the portable sing-box DNS policy.");
            server.detour = object.value(QStringLiteral("detour")).toString(QStringLiteral("direct")).trimmed().toLower();
            server.addressResolver = object.value(QStringLiteral("addressResolver")).toString().trimmed();
            if (server.detour != QStringLiteral("direct") && server.detour != QStringLiteral("proxy")) {
                result.error = QStringLiteral("DNS server detour must be direct or proxy.");
                return result;
            }
            server.insecure = object.value(QStringLiteral("insecure")).toBool(false);
            if (server.insecure) {
                result.error = QStringLiteral("Disabling DNS TLS certificate verification is not part of the portable CoreDeck DNS policy.");
                return result;
            }
            if (!readStringArray(object.value(QStringLiteral("domains")), &server.domains,
                                 QStringLiteral("server.domains"), true, &result.error))
                return result;
        } else {
            result.error = QStringLiteral("DNS servers must be strings or server objects.");
            return result;
        }
        static const QRegularExpression tagPattern(QStringLiteral("^[A-Za-z0-9_-]{1,48}$"));
        if (!tagPattern.match(server.tag).hasMatch() || tags.contains(server.tag)) {
            result.error = QStringLiteral("DNS server tags must be unique and contain only letters, digits, '_' or '-'.");
            return result;
        }
        if (server.type == QStringLiteral("local") && server.detour == QStringLiteral("proxy")) {
            result.error = QStringLiteral("The local DNS server cannot use a proxy detour.");
            return result;
        }
        if (server.type == QStringLiteral("local") && !server.addressResolver.isEmpty()) {
            result.error = QStringLiteral("The local DNS server cannot declare an addressResolver.");
            return result;
        }
        tags.insert(server.tag);
        servers.append(server);
        ++index;
    }

    QHash<QString, QString> resolverDependencies;
    QHash<QString, Server> serversByTag;
    for (const Server& server : servers) serversByTag.insert(server.tag, server);
    for (const Server& server : servers) {
        QHostAddress literalAddress;
        const bool endpointIsIp = literalAddress.setAddress(server.host);
        if (!server.addressResolver.isEmpty()) {
            if (!tags.contains(server.addressResolver) || server.addressResolver == server.tag) {
                result.error = QStringLiteral("DNS server '%1' references an unknown or self-referential addressResolver.")
                    .arg(server.tag);
                return result;
            }
            const Server resolver = serversByTag.value(server.addressResolver);
            QHostAddress resolverAddress;
            if ((!resolver.detour.isEmpty() && resolver.detour != QStringLiteral("direct")) ||
                !resolverAddress.setAddress(resolver.host)) {
                result.singBoxError = QStringLiteral("DNS addressResolver '%1' must be a direct server with a literal IP endpoint to prevent recursive DNS lookups.")
                    .arg(server.addressResolver);
            }
            resolverDependencies.insert(server.tag, server.addressResolver);
            result.xrayError = QStringLiteral("DNS addressResolver is sing-box-specific; this policy requires sing-box.");
        } else if (!endpointIsIp && server.type != QStringLiteral("local")) {
            result.singBoxError = QStringLiteral("DNS server '%1' uses a hostname without addressResolver; add a direct bootstrap DNS server with a literal IP endpoint to prevent resolver loops.")
                .arg(server.tag);
        }
    }
    for (const Server& server : servers) {
        QSet<QString> seen;
        QString current = server.tag;
        while (resolverDependencies.contains(current)) {
            if (seen.contains(current)) {
                result.error = QStringLiteral("DNS addressResolver references contain a cycle.");
                return result;
            }
            seen.insert(current);
            current = resolverDependencies.value(current);
        }
    }

    QString finalTag = root.value(QStringLiteral("final")).toString().trimmed();
    if (finalTag.isEmpty()) finalTag = servers.first().tag;
    if (!tags.contains(finalTag)) {
        result.error = QStringLiteral("DNS final references an unknown server tag: %1").arg(finalTag);
        return result;
    }

    QVector<Rule> rules;
    const QJsonValue rulesValue = root.value(QStringLiteral("rules"));
    if (!rulesValue.isUndefined() && !rulesValue.isArray()) {
        result.error = QStringLiteral("DNS rules must be an array.");
        return result;
    }
    if (rulesValue.toArray().size() > 128) {
        result.error = QStringLiteral("DNS policy exceeds the 128-rule limit.");
        return result;
    }
    for (const QJsonValue& value : rulesValue.toArray()) {
        Rule rule;
        if (!parseRule(value, tags, &rule, &result.error)) return result;
        rules.append(rule);
    }

    QJsonArray singServers;
    QJsonArray xrayServers;
    static const QSet<QString> supportedSourceFields{
        QStringLiteral("tag"), QStringLiteral("address"), QStringLiteral("port"),
        QStringLiteral("domains"), QStringLiteral("detour"), QStringLiteral("addressResolver"),
        QStringLiteral("insecure"), QStringLiteral("skipFallback")
    };
    for (const Server& server : servers) {
        for (auto it = server.sourceObject.begin(); it != server.sourceObject.end(); ++it) {
            if (!supportedSourceFields.contains(it.key())) {
                result.singBoxError = QStringLiteral("Imported Xray DNS server field '%1' has no equivalent in the sing-box policy.")
                    .arg(it.key());
                break;
            }
        }
        QJsonObject singServer{{QStringLiteral("type"), server.type},
                               {QStringLiteral("tag"), server.tag}};
        if (!server.host.isEmpty()) singServer.insert(QStringLiteral("server"), server.host);
        if (server.port > 0) singServer.insert(QStringLiteral("server_port"), server.port);
        if (!server.path.isEmpty()) singServer.insert(QStringLiteral("path"), server.path);
        if (!server.addressResolver.isEmpty())
            singServer.insert(QStringLiteral("domain_resolver"), server.addressResolver);
        if (!server.detour.isEmpty() && server.type != QStringLiteral("local"))
            singServer.insert(QStringLiteral("detour"), server.detour);
        if (server.type == QStringLiteral("tls") || server.type == QStringLiteral("https"))
            singServer.insert(QStringLiteral("tls"), QJsonObject{{QStringLiteral("enabled"), true},
                {QStringLiteral("insecure"), server.insecure}});
        singServers.append(singServer);

        if (!result.xrayError.isEmpty()) continue;
        QJsonObject xrayServer = server.sourceObject;
        xrayServer.remove(QStringLiteral("detour"));
        xrayServer.remove(QStringLiteral("addressResolver"));
        xrayServer.remove(QStringLiteral("insecure"));
        if (!server.addressResolver.isEmpty()) {
            result.xrayError = QStringLiteral("DNS addressResolver is sing-box-specific; this policy requires sing-box.");
        } else if (server.detour == QStringLiteral("proxy")) {
            result.xrayError = QStringLiteral("Xray DNS cannot guarantee a per-server proxy detour; this policy requires sing-box.");
        } else if (server.type == QStringLiteral("https")) {
            QHostAddress httpsIp;
            QString authority = httpsIp.setAddress(server.host)
                && server.host.contains(QLatin1Char(':'))
                ? QStringLiteral("[%1]").arg(server.host) : server.host;
            if (server.port != 443) authority += QStringLiteral(":%1").arg(server.port);
            xrayServer.insert(QStringLiteral("address"),
                QStringLiteral("https://%1%2").arg(authority, server.path));
        } else if (server.type == QStringLiteral("udp") || server.type == QStringLiteral("tcp")) {
            xrayServer.insert(QStringLiteral("address"), server.host);
            xrayServer.insert(QStringLiteral("port"), server.port);
        } else {
            result.xrayError = QStringLiteral("Xray DNS policy supports UDP, TCP and HTTPS servers; '%1' requires sing-box.")
                .arg(server.type);
        }
        if (result.xrayError.isEmpty()) {
            if (!server.domains.isEmpty()) {
                QJsonArray domains;
                for (const QString& domain : server.domains) domains.append(domain);
                xrayServer.insert(QStringLiteral("domains"), domains);
            }
            xrayServer.insert(QStringLiteral("_coredeck_tag"), server.tag);
            xrayServers.append(xrayServer);
        }
    }

    const auto stripSelectorPrefix = [](const QStringList& values, const QString& prefix) {
        QStringList normalized;
        for (const QString& value : values)
            normalized.append(value.startsWith(prefix) ? value.mid(prefix.size()) : value);
        return normalized;
    };
    QJsonArray singRules;
    const auto appendSingRule = [&singRules](const QStringList& values, const QString& field, const QString& tag) {
        if (values.isEmpty()) return;
        QJsonArray array;
        for (const QString& value : values) array.append(value);
        singRules.append(QJsonObject{{QStringLiteral("action"), QStringLiteral("route")},
            {field, array}, {QStringLiteral("server"), tag}});
    };
    for (const Server& server : servers) {
        QStringList exact, suffix, keyword, regex;
        for (const QString& domain : server.domains) {
            if (domain.startsWith(QStringLiteral("geosite:"))) {
                result.singBoxError = QStringLiteral("Xray geosite DNS selectors require a matching sing-box rule-set and cannot be translated implicitly.");
            } else if (domain.startsWith(QStringLiteral("full:"))) exact.append(domain.mid(5));
            else if (domain.startsWith(QStringLiteral("domain:"))) suffix.append(domain.mid(7));
            else if (domain.startsWith(QStringLiteral("keyword:"))) keyword.append(domain.mid(8));
            else if (domain.startsWith(QStringLiteral("regexp:"))) regex.append(domain.mid(7));
            else exact.append(domain);
        }
        appendSingRule(exact, QStringLiteral("domain"), server.tag);
        appendSingRule(suffix, QStringLiteral("domain_suffix"), server.tag);
        appendSingRule(keyword, QStringLiteral("domain_keyword"), server.tag);
        appendSingRule(regex, QStringLiteral("domain_regex"), server.tag);
    }
    for (const Rule& rule : rules) {
        QStringList exact, suffix, keyword, regex;
        for (const QString& domain : rule.domain) {
            if (domain.startsWith(QStringLiteral("geosite:"))) {
                result.singBoxError = QStringLiteral("Xray geosite DNS selectors require a matching sing-box rule-set and cannot be translated implicitly.");
            } else if (domain.startsWith(QStringLiteral("full:"))) {
                exact.append(domain.mid(5));
            } else if (domain.startsWith(QStringLiteral("domain:"))) {
                suffix.append(domain.mid(7));
            } else if (domain.startsWith(QStringLiteral("keyword:"))) {
                keyword.append(domain.mid(8));
            } else if (domain.startsWith(QStringLiteral("regexp:"))) {
                regex.append(domain.mid(7));
            } else {
                exact.append(domain);
            }
        }
        appendSingRule(exact, QStringLiteral("domain"), rule.server);
        suffix.append(stripSelectorPrefix(rule.domainSuffix, QStringLiteral("domain:")));
        appendSingRule(suffix, QStringLiteral("domain_suffix"), rule.server);
        keyword.append(stripSelectorPrefix(rule.domainKeyword, QStringLiteral("keyword:")));
        appendSingRule(keyword, QStringLiteral("domain_keyword"), rule.server);
        regex.append(stripSelectorPrefix(rule.domainRegex, QStringLiteral("regexp:")));
        appendSingRule(regex, QStringLiteral("domain_regex"), rule.server);
        appendSingRule(rule.ipCidr, QStringLiteral("ip_cidr"), rule.server);
    }

    if (result.xrayError.isEmpty()) {
        const auto appendXrayDomains = [&xrayServers](const QString& tag, const QStringList& values,
                                                       const QString& prefix) {
            if (values.isEmpty()) return;
            for (qsizetype i = 0; i < xrayServers.size(); ++i) {
                QJsonObject server = xrayServers.at(i).toObject();
                if (server.value(QStringLiteral("_coredeck_tag")).toString() != tag) continue;
                QJsonArray domains = server.value(QStringLiteral("domains")).toArray();
                for (const QString& value : values) {
                    const bool alreadyPrefixed = value.startsWith(QStringLiteral("full:")) ||
                        value.startsWith(QStringLiteral("domain:")) ||
                        value.startsWith(QStringLiteral("keyword:")) ||
                        value.startsWith(QStringLiteral("regexp:")) ||
                        value.startsWith(QStringLiteral("geosite:"));
                    domains.append(alreadyPrefixed ? value : prefix + value);
                }
                server.insert(QStringLiteral("domains"), domains);
                xrayServers.replace(i, server);
                return;
            }
        };
        for (const Rule& rule : rules) {
            if (!rule.ipCidr.isEmpty()) {
                result.xrayError = QStringLiteral("Xray DNS server selection does not support IP-CIDR DNS rules; use sing-box or the routing rules for IP destinations.");
                break;
            }
            appendXrayDomains(rule.server, rule.domain, QStringLiteral("full:"));
            appendXrayDomains(rule.server, rule.domainSuffix, QStringLiteral("domain:"));
            appendXrayDomains(rule.server, rule.domainKeyword, QStringLiteral("keyword:"));
            appendXrayDomains(rule.server, rule.domainRegex, QStringLiteral("regexp:"));
        }
        if (result.xrayError.isEmpty()) {
            for (qsizetype i = 0; i < xrayServers.size(); ++i) {
                if (xrayServers.at(i).toObject().value(QStringLiteral("_coredeck_tag")).toString() != finalTag)
                    continue;
                if (i > 0) xrayServers.prepend(xrayServers.takeAt(i));
                break;
            }
            for (qsizetype i = 0; i < xrayServers.size(); ++i) {
                QJsonObject server = xrayServers.at(i).toObject();
                server.remove(QStringLiteral("_coredeck_tag"));
                xrayServers.replace(i, server);
            }
        } else {
            xrayServers = {};
        }
    }

    if (strategy == QStringLiteral("prefer_ipv4") || strategy == QStringLiteral("prefer_ipv6"))
        result.xrayError = QStringLiteral("Xray supports AsIs, IPv4-only or IPv6-only DNS strategies, but not preference semantics; choose as_is, ipv4_only or ipv6_only.");
    const QString xrayStrategy = strategy == QStringLiteral("as_is") ? QStringLiteral("AsIs")
        : strategy == QStringLiteral("ipv4_only") ? QStringLiteral("UseIPv4")
        : QStringLiteral("UseIPv6");
    QJsonObject xrayDns;
    if (result.xrayError.isEmpty()) {
        xrayDns = QJsonObject{{QStringLiteral("servers"), xrayServers},
                              {QStringLiteral("queryStrategy"), xrayStrategy}};
        if (root.value(QStringLiteral("hosts")).isObject())
            xrayDns.insert(QStringLiteral("hosts"), root.value(QStringLiteral("hosts")).toObject());
        if (root.value(QStringLiteral("tag")).isString() && !root.value(QStringLiteral("tag")).toString().trimmed().isEmpty())
            xrayDns.insert(QStringLiteral("tag"), root.value(QStringLiteral("tag")).toString().trimmed());
        for (const QString& key : {QStringLiteral("disableFallback"), QStringLiteral("disableFallbackIfMatch"),
                                   QStringLiteral("clientIp")}) {
            if (root.contains(key)) xrayDns.insert(key, root.value(key));
        }
        static const QSet<QString> compiledRootFields{
            QStringLiteral("servers"), QStringLiteral("strategy"), QStringLiteral("queryStrategy"),
            QStringLiteral("final"), QStringLiteral("rules"), QStringLiteral("disableCache"),
            QStringLiteral("independentCache")
        };
        for (auto it = root.begin(); it != root.end(); ++it) {
            if (compiledRootFields.contains(it.key())) continue;
            xrayDns.insert(it.key(), it.value());
            if (it.key() != QStringLiteral("hosts") && it.key() != QStringLiteral("tag") &&
                it.key() != QStringLiteral("disableFallback") &&
                it.key() != QStringLiteral("disableFallbackIfMatch") &&
                it.key() != QStringLiteral("clientIp")) {
                result.singBoxError = QStringLiteral("Imported Xray DNS root field '%1' is preserved for Xray but has no verified sing-box mapping.")
                    .arg(it.key());
            }
        }
    }
    if (result.xrayError.isEmpty() && root.value(QStringLiteral("disableCache")).toBool(false))
        xrayDns.insert(QStringLiteral("disableCache"), true);

    QJsonObject singDns{{QStringLiteral("servers"), singServers},
                        {QStringLiteral("final"), finalTag},
                        {QStringLiteral("rules"), singRules},
                        {QStringLiteral("disable_cache"), root.value(QStringLiteral("disableCache")).toBool(false)},
                        {QStringLiteral("independent_cache"), root.value(QStringLiteral("independentCache")).toBool(false)}};
    if (strategy != QStringLiteral("as_is"))
        singDns.insert(QStringLiteral("strategy"), strategy);

    result.ok = true;
    result.singBox = singDns;
    result.xray = xrayDns;
    return result;
}

} // namespace coredeck
