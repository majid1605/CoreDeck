#pragma once

#include "domain/profile.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QList>
#include <QSet>

#include <algorithm>

namespace coredeck {

struct ChainServerResolution {
    QList<Server> servers;
    QString error;
    [[nodiscard]] bool ok() const noexcept { return error.isEmpty() && !servers.isEmpty(); }
};

[[nodiscard]] inline ChainServerResolution resolveChainServers(
    const QList<Server>& profileServers, const Server& selection) {
    if (selection.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0)
        return {{selection}, {}};
    if (!selection.enabled)
        return {{}, QStringLiteral("The selected Proxy Chain is disabled.")};

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(selection.settingsJson.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return {{}, QStringLiteral("The saved Proxy Chain definition is not valid JSON.")};

    const QJsonArray ids = document.object().value(QStringLiteral("serverIds")).toArray();
    if (ids.size() < 2)
        return {{}, QStringLiteral("A Proxy Chain must contain at least two hops.")};

    QSet<QUuid> seen;
    QList<Server> resolved;
    for (const auto& value : ids) {
        if (!value.isString())
            return {{}, QStringLiteral("A Proxy Chain hop ID is not a string.")};
        const QUuid id(value.toString());
        if (id.isNull() || seen.contains(id))
            return {{}, QStringLiteral("A Proxy Chain contains an invalid or duplicate hop ID.")};
        seen.insert(id);

        const auto found = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& server) { return server.id == id; });
        if (found == profileServers.cend())
            return {{}, QStringLiteral("A Proxy Chain references a missing server.")};
        if (found->profileId != selection.profileId)
            return {{}, QStringLiteral("A Proxy Chain cannot reference a server from another Profile.")};
        if (!found->enabled)
            return {{}, QStringLiteral("A Proxy Chain references a disabled server.")};
        if (found->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0)
            return {{}, QStringLiteral("Nested Proxy Chains are not supported.")};
        if (found->address.trimmed().isEmpty() || found->port == 0)
            return {{}, QStringLiteral("A Proxy Chain hop has an invalid endpoint.")};
        resolved.append(*found);
    }
    return {resolved, {}};
}

} // namespace coredeck
