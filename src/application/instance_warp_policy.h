#pragma once

#include "core/chain_server_resolver.h"
#include "domain/instance.h"
#include "domain/profile.h"

#include <QString>
#include <optional>

namespace coredeck {

namespace instance_warp {

[[nodiscard]] inline bool isManagedWarpServer(const Server& server) {
    if (server.protocol.compare(QStringLiteral("masque"), Qt::CaseInsensitive) != 0)
        return false;
    const QJsonDocument settings = QJsonDocument::fromJson(
        server.settingsJson.trimmed().isEmpty() ? QByteArrayLiteral("{}") : server.settingsJson.toUtf8());
    return settings.isObject() && settings.object().value(QStringLiteral("warpManaged")).toBool();
}

struct Eligibility {
    bool ok{false};
    QString error;
    [[nodiscard]] explicit operator bool() const noexcept { return ok; }
};

[[nodiscard]] inline Eligibility checkEligibility(const Instance& instance, bool warpRegistered,
                                                  bool verifiedSingBoxLxSelected) {
    if (instance.coreType != CoreType::SingBox)
        return {false, QStringLiteral("Cloudflare WARP requires the sing-box core; switch this Instance to sing-box first.")};
    if (!warpRegistered)
        return {false, QStringLiteral("Register a Cloudflare WARP device on the WARP Manager page before enabling it for an Instance.")};
    if (!verifiedSingBoxLxSelected)
        return {false, QStringLiteral("Select a verified sing-box-lx runtime in Tools > Core Manager; upstream sing-box cannot serve the WARP MASQUE transport.")};
    if (!instance.rawConfig.trimmed().isEmpty())
        return {false, QStringLiteral("WARP routing needs a generated configuration; clear the custom JSON override for this Instance first.")};
    if (instance.profileId.isNull())
        return {false, QStringLiteral("Assign a Profile to this Instance before enabling Cloudflare WARP.")};
    return {true, {}};
}

[[nodiscard]] inline std::optional<Server> findManagedWarpServer(const QList<Server>& profileServers) {
    for (const Server& server : profileServers)
        if (isManagedWarpServer(server)) return server;
    return std::nullopt;
}

[[nodiscard]] inline ChainServerResolution resolveInstanceServers(
    const QList<Server>& profileServers, const Instance& instance,
    const std::optional<Server>& managedWarpServer, const ServerMaterializer& materialize = {}) {
    const ChainServerResolution base =
        coredeck::resolveInstanceServers(profileServers, instance, materialize);
    if (!base.ok() || !managedWarpServer.has_value() || !instance.warpEnabled)
        return base;
    if (managedWarpServer->id == instance.serverId)
        return base;
    if (!managedWarpServer->enabled)
        return {{}, QStringLiteral("The managed Cloudflare WARP server is disabled in this Profile.")};

    for (const Server& hop : base.servers) {
        if (hop.id == managedWarpServer->id)
            return base;
    }
    ChainServerResolution result;
    result.servers.append(*managedWarpServer);
    for (const Server& hop : base.servers)
        result.servers.append(hop);
    return result;
}

} // namespace instance_warp
} // namespace coredeck
