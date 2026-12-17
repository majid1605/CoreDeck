#include "ui/application_controller.h"

namespace coredeck {

QVariantList ApplicationController::prepareProfilesModel() const {
    QVariantList result;
    const auto profiles = profileRepository_->profiles();
    const auto statistics = profileRepository_->profileStatistics();
    const auto instances = instanceRepository_->all();
    result.reserve(profiles.size());

    for (const auto& profile : profiles) {
        const QString key = profile.id.toString(QUuid::WithoutBraces);
        result.append(prepareProfileMap(profile, statistics.value(key), instances));
    }
    return result;
}

QVariantList ApplicationController::prepareServersModel() const {
    QVariantList result;
    if (activeProfileId_.isEmpty()) return result;

    QUuid profileUuid(activeProfileId_);
    auto servers = profileRepository_->servers(profileUuid);
    for (const auto& server : servers) {
        result.append(prepareServerMap(server));
    }
    return result;
}

QVariantList ApplicationController::prepareSubscriptionsModel() const {
    QVariantList result;
    if (activeProfileId_.isEmpty()) return result;

    QUuid profileUuid(activeProfileId_);
    auto subs = profileRepository_->subscriptions(profileUuid);
    const auto serverCounts = profileRepository_->subscriptionServerCounts(profileUuid);
    for (const auto& sub : subs) {
        result.append(prepareSubscriptionMap(sub,
            serverCounts.value(sub.id.toString(QUuid::WithoutBraces), 0)));
    }
    return result;
}



QVariantList ApplicationController::getProfileSubscriptions(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto subs = profileRepository_->subscriptions(profileUuid);
    const auto serverCounts = profileRepository_->subscriptionServerCounts(profileUuid);
    QVariantList result;
    for (const auto& sub : subs) {
        result.append(prepareSubscriptionMap(sub,
            serverCounts.value(sub.id.toString(QUuid::WithoutBraces), 0)));
    }
    return result;
}

QVariantMap ApplicationController::prepareSubscriptionMap(const Subscription& sub, int serverCount) const {
    QVariantMap map;
    map["id"] = sub.id.toString(QUuid::WithoutBraces);
    map["profileId"] = sub.profileId.toString(QUuid::WithoutBraces);
    map["name"] = sub.name;
    map["url"] = sub.url;
    map["enabled"] = sub.enabled;
    map["lastRefresh"] = sub.lastUpdatedUtc;
    map["refreshInterval"] = sub.updateIntervalMinutes;
    map["serverCount"] = qMax(0, serverCount);
    map["inFlight"] = false;
    return map;
}


QVariantList ApplicationController::prepareInstancesModel() const {
    QVariantList result;
    const auto instances = instanceRepository_->all();
    const auto profiles = profileRepository_->profiles();

    QHash<QUuid, QString> profileNames;
    QHash<QUuid, QVariantMap> serversById;
    for (const Profile& profile : profiles) {
        profileNames.insert(profile.id, profile.name);
        const auto servers = profileRepository_->servers(profile.id);
        for (const Server& server : servers)
            serversById.insert(server.id, prepareServerMap(server));
    }

    for (const auto& instance : instances) {
        if (instance.coreType == CoreType::Tor) continue;
        result.append(prepareInstanceMap(instance, profileNames.value(instance.profileId),
                                         serversById.value(instance.serverId)));
    }
    return result;
}


QVariantMap ApplicationController::prepareInstanceMap(const Instance& instance,
                                                       const QString& profileName,
                                                       const QVariantMap& selectedServer) const {
    QVariantMap map;
    map["id"] = instance.id.toString(QUuid::WithoutBraces);
    map["name"] = instance.name;
    map["coreType"] = static_cast<int>(instance.coreType);
    map["profileId"] = instance.profileId.toString(QUuid::WithoutBraces);
    map["serverId"] = instance.serverId.toString(QUuid::WithoutBraces);
    QVariantList legacyChainIds;
    for (const QUuid& id : instance.chainServerIds)
        legacyChainIds.append(id.toString(QUuid::WithoutBraces));
    map["chainServerIds"] = legacyChainIds;
    map["socksPort"] = instance.socksPort;
    map["httpPort"] = instance.httpPort;
    map["metricsPort"] = instance.socksPort <= 45535 ? instance.socksPort + 20000 : 0;
    map["listenAddress"] = QStringLiteral("127.0.0.1");
    map["inboundType"] = QStringLiteral("socks+http");
    map["routingRules"] = instance.routingRulesJson;
    map["options"] = instance.optionsJson;
    map["dns"] = instance.dnsJson;
    map["autoStart"] = instance.autoStart;
    map["logLevel"] = static_cast<int>(instance.logLevel);

    const Instance* regInstance = instanceRegistry_->find(instance.id);
    const InstanceState runtimeState = regInstance ? regInstance->state : InstanceState::Stopped;
    map["state"] = instanceStateName(runtimeState);
    map["stateCode"] = static_cast<int>(runtimeState);
    map["stateName"] = instanceStateName(runtimeState);
    map["running"] = runtimeState == InstanceState::Running;
    map["core"] = instance.coreType == CoreType::Xray ? QStringLiteral("xray")
                  : (instance.coreType == CoreType::SingBox ? QStringLiteral("singbox")
                  : (instance.coreType == CoreType::Tor ? QStringLiteral("tor") : QStringLiteral("external")));
    map["torBootstrapPercent"] = torBootstrapPercent_.value(instance.id, 0);
    map["torBootstrapped"] = instance.coreType == CoreType::Tor && torBootstrapPercent_.value(instance.id, 0) >= 100;
    map["profileName"] = profileName;
    const int selectedChainHopCount = selectedServer.value("serverIds").toList().size();
    const bool selectedServerIsChain = selectedServer.value("protocol").toString().compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0;
    const int chainHopCount = selectedServerIsChain ? selectedChainHopCount
        : (instance.serverId.isNull() ? instance.chainServerIds.size() : 0);
    map["chainName"] = chainHopCount > 0 ? QStringLiteral("%1 hops").arg(chainHopCount) : QStringLiteral("Direct");
    map["outboundName"] = selectedServerIsChain
        ? QStringLiteral("%1 hops").arg(selectedChainHopCount)
        : selectedServer.value("endpoint", QStringLiteral("Direct"));
    map["serverName"] = map["outboundName"];
    const QString selectedTestStatus = selectedServer.value("testStatus").toString();
    map["testStatus"] = selectedTestStatus == QStringLiteral("Not tested")
        ? QStringLiteral("Not tested")
        : (selectedServer.value("testStatusPassed").toBool() ? QStringLiteral("Passed") : QStringLiteral("Failed"));
    map["testMessage"] = selectedServer.value("lastTestResult", QStringLiteral("Not tested"));
    if (selectedServer.value("downloadMbps").isValid())
        map["downloadMbps"] = selectedServer.value("downloadMbps");
    
    map["dnsJson"] = instance.dnsJson;
    map["routingRulesJson"] = instance.routingRulesJson;
    map["rawConfig"] = instance.rawConfig;

    // Traffic data
    map["uploadTotal"] = trafficCounters_.value(instance.id).first;
    map["downloadTotal"] = trafficCounters_.value(instance.id).second;

    // CPU and Memory data
    double cpuPct = instanceCpuPercent_.value(instance.id, 0.0);
    quint64 memBytes = instanceMemoryBytes_.value(instance.id, 0);
    map["cpuPct"] = cpuPct > 0 ? QString::number(cpuPct, 'f', 1) + "%" : QStringLiteral("—");
    map["memMb"] = memBytes > 0 ? QString::number(memBytes / (1024 * 1024)) + " MB" : QStringLiteral("—");

    return map;
}

} // namespace coredeck
