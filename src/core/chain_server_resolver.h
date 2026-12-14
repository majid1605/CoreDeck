#pragma once

#include "domain/profile.h"
#include "domain/instance.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QList>
#include <QSet>

#include <algorithm>
#include <functional>

namespace coredeck {

struct ChainServerResolution {
    QList<Server> servers;
    QString error;
    [[nodiscard]] bool ok() const noexcept { return error.isEmpty() && !servers.isEmpty(); }
};

using ServerMaterializer = std::function<bool(Server&, QString*)>;

[[nodiscard]] inline ChainServerResolution resolveChainServers(
    const QList<Server>& profileServers, const Server& selection,
    const ServerMaterializer& materialize = {}) {
    if (selection.profileId.isNull())
        return {{}, QStringLiteral("The selected server is not assigned to a Profile.")};
    if (!selection.enabled)
        return {{}, QStringLiteral("The selected server is disabled.")};

    QSet<QUuid> resolvedIds;
    QSet<QUuid> visiting;
    QList<Server> resolved;
    QString error;

    const auto findServer = [&](const QUuid& id) -> const Server* {
        const auto found = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& server) { return server.id == id; });
        return found == profileServers.cend() ? nullptr : &*found;
    };

    std::function<bool(const Server&, const QString&)> appendNormal;
    appendNormal = [&](const Server& server, const QString& relation) -> bool {
        Server candidate = server;
        if (materialize && !materialize(candidate, &error)) return false;
        const Server& current = candidate;
        if (current.profileId != selection.profileId) {
            error = QStringLiteral("%1 belongs to another Profile.").arg(relation);
            return false;
        }
        if (!current.enabled) {
            error = QStringLiteral("%1 is disabled.").arg(relation);
            return false;
        }
        if (current.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
            error = QStringLiteral("%1 is a Chain; nested Chain records are not supported as hops.").arg(relation);
            return false;
        }
        if (current.address.trimmed().isEmpty() || current.port == 0) {
            error = QStringLiteral("%1 has an invalid endpoint.").arg(relation);
            return false;
        }
        if (current.id.isNull()) {
            error = QStringLiteral("%1 has an invalid Server ID.").arg(relation);
            return false;
        }
        if (visiting.contains(current.id)) {
            error = QStringLiteral("A Proxy Chain contains a circular dial-through dependency at %1.").arg(relation);
            return false;
        }
        // A dependency may already have appeared earlier in an explicitly
        // ordered Chain. That is satisfied; duplicate explicit hops are
        // rejected by the caller below.
        if (resolvedIds.contains(current.id))
            return true;

        visiting.insert(current.id);
        QJsonParseError parseError;
        const QByteArray settingsBytes = current.settingsJson.trimmed().isEmpty()
            ? QByteArrayLiteral("{}") : current.settingsJson.toUtf8();
        const QJsonDocument settings = QJsonDocument::fromJson(settingsBytes, &parseError);
        if (parseError.error != QJsonParseError::NoError || !settings.isObject()) {
            visiting.remove(current.id);
            error = QStringLiteral("%1 has invalid protocol settings JSON.").arg(relation);
            return false;
        }
        const QJsonValue dialerValue = settings.object().value(QStringLiteral("dialerServerIds"));
        if (!dialerValue.isUndefined()) {
            if (!dialerValue.isArray()) {
                visiting.remove(current.id);
                error = QStringLiteral("%1 has an invalid dial-through definition.").arg(relation);
                return false;
            }
            const QJsonArray dialerIds = dialerValue.toArray();
            QSet<QUuid> localDialerIds;
            for (qsizetype i = 0; i < dialerIds.size(); ++i) {
                if (!dialerIds.at(i).isString()) {
                    visiting.remove(current.id);
                    error = QStringLiteral("%1 has a non-string dial-through Hop ID at position %2.").arg(relation).arg(i + 1);
                    return false;
                }
                const QUuid hopId(dialerIds.at(i).toString());
                if (hopId.isNull() || localDialerIds.contains(hopId)) {
                    visiting.remove(current.id);
                    error = QStringLiteral("%1 has an invalid or duplicate dial-through Hop ID at position %2.").arg(relation).arg(i + 1);
                    return false;
                }
                localDialerIds.insert(hopId);
                const Server* hop = findServer(hopId);
                if (!hop) {
                    visiting.remove(current.id);
                    error = QStringLiteral("%1 references a missing dial-through Hop at position %2.").arg(relation).arg(i + 1);
                    return false;
                }
                if (!appendNormal(*hop, QStringLiteral("Dial-through Hop %1 for %2").arg(i + 1).arg(current.name))) {
                    visiting.remove(current.id);
                    return false;
                }
            }
        }
        visiting.remove(current.id);
        resolvedIds.insert(current.id);
        resolved.append(current);
        return true;
    };

    if (selection.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(selection.settingsJson.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject())
            return {{}, QStringLiteral("The saved Proxy Chain definition is not valid JSON.")};

        const QJsonArray ids = document.object().value(QStringLiteral("serverIds")).toArray();
        if (ids.isEmpty())
            return {{}, QStringLiteral("A Proxy Chain must contain at least one hop.")};

        QSet<QUuid> explicitIds;
        for (qsizetype i = 0; i < ids.size(); ++i) {
            if (!ids.at(i).isString())
                return {{}, QStringLiteral("A Proxy Chain hop ID at position %1 is not a string.").arg(i + 1)};
            const QUuid id(ids.at(i).toString());
            if (id.isNull() || explicitIds.contains(id))
                return {{}, QStringLiteral("A Proxy Chain contains an invalid or duplicate Hop ID at position %1.").arg(i + 1)};
            explicitIds.insert(id);
            if (resolvedIds.contains(id))
                return {{}, QStringLiteral("A Proxy Chain is not ordered from entry to exit: Hop %1 was already resolved as a dial-through dependency.").arg(i + 1)};
            const Server* hop = findServer(id);
            if (!hop)
                return {{}, QStringLiteral("A Proxy Chain references a missing Hop at position %1.").arg(i + 1)};
            if (!appendNormal(*hop, QStringLiteral("Chain Hop %1 (%2)").arg(i + 1).arg(hop->name)))
                return {{}, error};
        }
    } else {
        if (!appendNormal(selection, QStringLiteral("Selected server")))
            return {{}, error};
    }

    return {resolved, {}};
}

[[nodiscard]] inline ChainServerResolution resolveInstanceServers(
    const QList<Server>& profileServers, const Instance& instance,
    const ServerMaterializer& materialize = {}) {
    if (instance.profileId.isNull())
        return {{}, QStringLiteral("The Instance has no assigned Profile.")};

    // The selected Server/Chain ID is the stable source of truth. A copied
    // chainServerIds list is only a fallback for older records without server_id.
    if (!instance.serverId.isNull()) {
        const auto selected = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& server) { return server.id == instance.serverId; });
        if (selected == profileServers.cend())
            return {{}, QStringLiteral("The selected server no longer exists in the assigned Profile.")};
        return resolveChainServers(profileServers, *selected, materialize);
    }

    if (!instance.chainServerIds.isEmpty()) {
        QJsonArray ids;
        for (const QUuid& id : instance.chainServerIds)
            ids.append(id.toString(QUuid::WithoutBraces));
        Server legacySelection;
        legacySelection.profileId = instance.profileId;
        legacySelection.protocol = QStringLiteral("chain");
        legacySelection.settingsJson = QString::fromUtf8(QJsonDocument(
            QJsonObject{{QStringLiteral("serverIds"), ids}}).toJson(QJsonDocument::Compact));
        return resolveChainServers(profileServers, legacySelection, materialize);
    }

    return {{}, QStringLiteral("The Instance has no selected server.")};
}

} // namespace coredeck
