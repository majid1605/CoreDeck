#include "core/xray_config_importer.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QUuid>
#include <QSet>
#include <QUrl>
#include <QMap>
#include <algorithm>

namespace coredeck {

namespace {

QString valueString(const QJsonObject& object, const QString& key, const QString& fallback = {}) {
    const auto value = object.value(key);
    if (value.isString()) return value.toString();
    if (value.isDouble()) return QString::number(value.toInt());
    return fallback;
}

QJsonObject valueObject(const QJsonObject& object, const QString& key) {
    const auto value = object.value(key);
    if (value.isObject()) return value.toObject();
    return {};
}

QJsonArray valueArray(const QJsonObject& object, const QString& key) {
    const auto value = object.value(key);
    if (value.isArray()) return value.toArray();
    return {};
}

} // namespace

bool XrayConfigImporter::isSupportedProtocol(const QString& protocol) {
    // These are outbound protocols understood by Xray-core. sing-box-only
    // protocols must not be offered as Xray servers.
    static const QSet<QString> supported = {
        "vless", "vmess", "trojan", "shadowsocks", "socks", "http",
        "wireguard", "hysteria", "masque"
    };
    return supported.contains(protocol.toLower());
}

QString XrayConfigImporter::classifyUnsupportedProtocol(const QString& protocol) {
    const QString lower = protocol.toLower();
    if (lower == "freedom" || lower == "direct") return QStringLiteral("Direct/Infrastructure outbound (not a selectable server)");
    if (lower == "blackhole" || lower == "block") return QStringLiteral("Blocking outbound (not a selectable server)");
    if (lower == "dns") return QStringLiteral("DNS outbound (not a selectable server)");
    if (lower == "loopback") return QStringLiteral("Loopback outbound (not a selectable server)");
    return QStringLiteral("Unsupported protocol: %1").arg(protocol);
}

void XrayConfigImporter::parseOutbound(const QJsonObject& obj, QList<OutboundInfo>& outbounds, QString& error) {
    const QString tag = valueString(obj, "tag");
    if (tag.isEmpty()) {
        error = QStringLiteral("Outbound missing required 'tag' field");
        return;
    }

    const QString protocol = valueString(obj, "protocol");
    if (protocol.isEmpty()) {
        error = QStringLiteral("Outbound '%1' missing required 'protocol' field").arg(tag);
        return;
    }

    OutboundInfo info;
    info.tag = tag;
    info.protocol = protocol.toLower();
    info.rawJson = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    info.settings = valueObject(obj, "settings");
    info.streamSettings = valueObject(obj, "streamSettings");
    // proxySettings is a top-level OutboundObject field in Xray JSON.
    info.proxySettings = valueObject(obj, "proxySettings");
    info.isSelectable = isSupportedProtocol(protocol);
    info.unsupportedReason = info.isSelectable ? QString() : classifyUnsupportedProtocol(protocol);

    const QJsonObject nestedProxySettings = valueObject(info.settings, "proxySettings");
    const QJsonObject legacyProxySettings = !info.proxySettings.isEmpty()
        ? info.proxySettings : nestedProxySettings;
    if (info.isSelectable && !legacyProxySettings.isEmpty() &&
        !legacyProxySettings.value(QStringLiteral("transportLayer")).toBool(false)) {
        info.isSelectable = false;
        info.unsupportedReason = QStringLiteral(
            "Legacy Layer-7 proxySettings was removed from current Xray releases; only transportLayer=true can be migrated.");
    }

    outbounds.append(info);
}

void XrayConfigImporter::extractDependencyGraph(const QList<OutboundInfo>& outbounds, QMap<QString, QStringList>& dialerProxyMap) {
    for (const auto& info : outbounds) {
        const QJsonObject sockopt = valueObject(info.streamSettings, "sockopt");
        const QString dialerProxy = valueString(sockopt, "dialerProxy");
        if (!dialerProxy.isEmpty()) {
            dialerProxyMap[info.tag].append(dialerProxy);
        }

        // Xray's proxySettings is a top-level outbound field. Keep support for
        // older CoreDeck imports that stored it under settings as well.
        const QString topLevelProxyTag = valueString(info.proxySettings, "tag");
        if (!topLevelProxyTag.isEmpty() && !dialerProxyMap[info.tag].contains(topLevelProxyTag))
            dialerProxyMap[info.tag].append(topLevelProxyTag);

        const QJsonObject nestedProxySettings = valueObject(info.settings, "proxySettings");
        const QString nestedProxyTag = valueString(nestedProxySettings, "tag");
        if (!nestedProxyTag.isEmpty() && !dialerProxyMap[info.tag].contains(nestedProxyTag))
            dialerProxyMap[info.tag].append(nestedProxyTag);
    }
}

bool XrayConfigImporter::validateNoCycles(const QMap<QString, QStringList>& dialerProxyMap, QString& error) {
    QMap<QString, int> state; // 0 = unvisited, 1 = visiting, 2 = visited

    std::function<bool(const QString&)> dfs = [&](const QString& tag) -> bool {
        state[tag] = 1;
        for (const QString& dep : dialerProxyMap.value(tag)) {
            if (state.value(dep, 0) == 1) {
                error = QStringLiteral("Circular dependency detected involving outbound '%1' -> '%2'").arg(tag, dep);
                return false;
            }
            if (state.value(dep, 0) == 0) {
                if (!dfs(dep)) return false;
            }
        }
        state[tag] = 2;
        return true;
    };

    for (const QString& tag : dialerProxyMap.keys()) {
        if (state.value(tag, 0) == 0) {
            if (!dfs(tag)) return false;
        }
    }
    return true;
}

bool XrayConfigImporter::validateReferences(const QList<OutboundInfo>& outbounds, const QMap<QString, QStringList>& dialerProxyMap, QString& error) {
    QSet<QString> existingTags;
    for (const auto& info : outbounds) {
        existingTags.insert(info.tag);
    }

    for (auto it = dialerProxyMap.constBegin(); it != dialerProxyMap.constEnd(); ++it) {
        const QString& tag = it.key();
        QSet<QString> uniqueDependencies;
        for (const QString& dependency : it.value())
            uniqueDependencies.insert(dependency);
        if (uniqueDependencies.size() > 1) {
            error = QStringLiteral("Outbound '%1' has multiple proxy dependencies; CoreDeck can only represent one ordered dial-through Hop per outbound.").arg(tag);
            return false;
        }
        for (const QString& dep : it.value()) {
            if (!existingTags.contains(dep)) {
                error = QStringLiteral("Outbound '%1' references missing outbound tag '%2' in its proxy dependency").arg(tag, dep);
                return false;
            }
        }
    }
    return true;
}

ImportedOutbound XrayConfigImporter::createImportedOutbound(const OutboundInfo& info, const QMap<QString, QUuid>& tagToId) {
    ImportedOutbound result;
    result.originalTag = info.tag;
    result.protocol = info.protocol;
    result.rawOutboundJson = info.rawJson;
    result.selectable = info.isSelectable;
    result.unsupportedReason = info.unsupportedReason;

    if (tagToId.contains(info.tag)) {
        result.name = info.tag;
    } else {
        result.name = info.tag;
    }

    const QJsonObject& settings = info.settings;
    const QJsonObject& stream = info.streamSettings;

    // Extract address and port from settings
    if (settings.contains("vnext") && settings["vnext"].isArray()) {
        const QJsonArray vnext = settings["vnext"].toArray();
        if (!vnext.isEmpty() && vnext[0].isObject()) {
            const QJsonObject first = vnext[0].toObject();
            result.address = valueString(first, "address");
            result.port = static_cast<quint16>(valueString(first, "port", "0").toInt());
        }
    } else if (settings.contains("servers") && settings["servers"].isArray()) {
        const QJsonArray servers = settings["servers"].toArray();
        if (!servers.isEmpty() && servers[0].isObject()) {
            const QJsonObject first = servers[0].toObject();
            result.address = valueString(first, "address");
            result.port = static_cast<quint16>(valueString(first, "port", "0").toInt());
        }
    } else if (settings.contains("address") && settings.contains("port")) {
        result.address = valueString(settings, "address");
        result.port = static_cast<quint16>(valueString(settings, "port", "0").toInt());
    } else if (settings.value(QStringLiteral("peers")).isArray()) {
        // Xray WireGuard outbounds identify their remote endpoint in peers[].endpoint.
        const QJsonArray peers = settings.value(QStringLiteral("peers")).toArray();
        if (!peers.isEmpty() && peers.first().isObject()) {
            const QString endpoint = valueString(peers.first().toObject(), QStringLiteral("endpoint"));
            const QUrl endpointUrl(QStringLiteral("udp://") + endpoint);
            result.address = endpointUrl.host();
            const int endpointPort = endpointUrl.port(-1);
            if (endpointPort > 0 && endpointPort <= 65535)
                result.port = static_cast<quint16>(endpointPort);
        }
    }

    // The Profile Server model needs one concrete endpoint. Keep a raw outbound
    // selectable only when its endpoint can be represented in that model.
    if (result.selectable && (result.address.isEmpty() || result.port == 0)) {
        result.selectable = false;
        result.unsupportedReason = QStringLiteral("This Xray outbound has no single address/port endpoint that CoreDeck can select.");
    }

    // Build settingsJson with all relevant fields
    QJsonObject outboundSettings;
    for (auto it = settings.constBegin(); it != settings.constEnd(); ++it) {
        outboundSettings.insert(it.key(), it.value());
    }
    if (!stream.isEmpty()) {
        outboundSettings.insert(QStringLiteral("streamSettings"), stream);
    }

    // Preserve the complete Xray outbound (including top-level proxySettings,
    // mux, sendThrough, transport details, and future fields). The builder
    // remaps only the outbound tag and chain dependency when generating a
    // per-Instance config.
    outboundSettings.insert(QStringLiteral("_xrayRawOutbound"), info.rawJson);
    result.settingsJson = QJsonDocument(outboundSettings).toJson(QJsonDocument::Compact);
    return result;
}

XrayImportResult XrayConfigImporter::import(const QString& jsonText) const {
    XrayImportResult result;

    // Parse JSON
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        result.error = QStringLiteral("Invalid JSON: %1 at offset %2").arg(parseError.errorString()).arg(parseError.offset);
        return result;
    }
    if (!doc.isObject()) {
        result.error = QStringLiteral("Configuration must be a JSON object");
        return result;
    }

    const QJsonObject root = doc.object();
    result.rawJson = jsonText;
    result.dns = valueObject(root, "dns");
    const QJsonValue routingValue = root.value(QStringLiteral("routing"));
    if (routingValue.isObject())
        result.routing = routingValue.toObject();
    else if (routingValue.isArray())
        result.routing.insert(QStringLiteral("rules"), routingValue.toArray());
    const QJsonValue inboundsValue = root.value(QStringLiteral("inbounds"));
    if (inboundsValue.isArray())
        result.inbounds = inboundsValue.toArray();
    result.policy = valueObject(root, "policy");
    result.log = valueObject(root, "log");

    // Parse outbounds
    const QJsonArray outboundsArray = valueArray(root, "outbounds");
    if (outboundsArray.isEmpty()) {
        result.error = QStringLiteral("Configuration must contain at least one outbound");
        return result;
    }

    QList<OutboundInfo> outboundInfos;
    for (const auto& val : outboundsArray) {
        if (!val.isObject()) {
            result.warnings.append(QStringLiteral("Skipping non-object outbound"));
            continue;
        }
        parseOutbound(val.toObject(), outboundInfos, result.error);
        if (!result.error.isEmpty()) return result;
    }

    // Check for duplicate tags
    QSet<QString> seenTags;
    for (const auto& info : outboundInfos) {
        if (seenTags.contains(info.tag)) {
            result.error = QStringLiteral("Duplicate outbound tag: %1").arg(info.tag);
            return result;
        }
        seenTags.insert(info.tag);
    }

    // Extract dependency graph
    QMap<QString, QStringList> dialerProxyMap;
    extractDependencyGraph(outboundInfos, dialerProxyMap);

    // Validate dependencies
    if (!validateReferences(outboundInfos, dialerProxyMap, result.error)) {
        return result;
    }
    if (!validateNoCycles(dialerProxyMap, result.error)) {
        return result;
    }

    // Create tag to UUID mapping for selectable outbounds
    QMap<QString, QUuid> tagToId;
    for (const auto& info : outboundInfos) {
        if (info.isSelectable) {
            tagToId[info.tag] = QUuid::createUuid();
        }
    }

    // Build imported outbounds
    for (const auto& info : outboundInfos) {
        ImportedOutbound imported = createImportedOutbound(info, tagToId);
        if (imported.selectable) {
            result.tagToServerId[info.tag] = tagToId[info.tag].toString(QUuid::WithoutBraces);
        }
        result.outbounds.append(imported);
    }

    // Build chain hops from dependency graph
    for (auto it = dialerProxyMap.constBegin(); it != dialerProxyMap.constEnd(); ++it) {
        ImportedChainHop hop;
        hop.outboundTag = it.key();
        hop.dialerProxyTags = it.value();
        result.chainHops.append(hop);
    }

    result.ok = true;
    return result;
}

} // namespace coredeck