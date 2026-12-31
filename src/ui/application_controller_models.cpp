#include "ui/application_controller.h"

#include <algorithm>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>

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
    reportProfileReadError();
    if (!profileRepository_->lastError().isEmpty()) return result;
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
    if (instances.isEmpty()) return result;
    const auto profiles = profileRepository_->profiles();

    QHash<QUuid, QString> profileNames;
    QHash<QUuid, QVariantMap> serversById;
    for (const Profile& profile : profiles)
        profileNames.insert(profile.id, profile.name);
    // One joined query replaces a per-Profile server/test-summary query.
    const auto allServers = profileRepository_->allServers();
    reportProfileReadError();
    if (!profileRepository_->lastError().isEmpty()) return result;
    for (const Server& server : allServers)
        serversById.insert(server.id, prepareServerMap(server));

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
    map["profileId"] = instance.profileId.isNull() ? QString() : instance.profileId.toString(QUuid::WithoutBraces);
    map["serverId"] = instance.serverId.isNull() ? QString() : instance.serverId.toString(QUuid::WithoutBraces);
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
    map["warpEnabled"] = instance.warpEnabled;
    map["logLevel"] = static_cast<int>(instance.logLevel);

    const Instance* regInstance = instanceRegistry_->find(instance.id);
    const InstanceState runtimeState = regInstance ? regInstance->state : InstanceState::Stopped;
    map["state"] = instanceStateName(runtimeState);
    map["stateCode"] = static_cast<int>(runtimeState);
    map["stateName"] = instanceStateName(runtimeState);
    map["running"] = runtimeState == InstanceState::Running;
    map["core"] = instance.coreType == CoreType::Xray ? QStringLiteral("xray")
                  : (instance.coreType == CoreType::SingBox ? QStringLiteral("singbox")
                  : (instance.coreType == CoreType::Concord ? QStringLiteral("concord")
                  : (instance.coreType == CoreType::Tor ? QStringLiteral("tor") : QStringLiteral("external"))));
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


QVariantMap ApplicationController::prepareProfileMap(const Profile& profile,
                                                              const QVariantMap& statistics,
                                                              const QList<Instance>& instances) const {
    QVariantMap map;
    map["id"] = profile.id.toString(QUuid::WithoutBraces);
    map["name"] = profile.name;
    map["isActive"] = (profile.id.toString(QUuid::WithoutBraces) == activeProfileId_);
    map["dnsJson"] = profile.dnsJson;
    map["routingRulesJson"] = profile.routingRulesJson;
    map["serverCount"] = statistics.value(QStringLiteral("serverCount"), 0);
    map["subscriptionCount"] = statistics.value(QStringLiteral("subscriptionCount"), 0);
    map["manualServersCount"] = statistics.value(QStringLiteral("manualServersCount"), 0);
    map["subscriptionServersCount"] = statistics.value(QStringLiteral("subscriptionServersCount"), 0);
    map["firstSubscriptionId"] = statistics.value(QStringLiteral("firstSubscriptionId"));
    map["firstSubscriptionName"] = statistics.value(QStringLiteral("firstSubscriptionName"));
    map["firstSubscriptionUrl"] = statistics.value(QStringLiteral("firstSubscriptionUrl"));
    map["firstSubscriptionInterval"] = statistics.value(QStringLiteral("firstSubscriptionInterval"), 0);
    map["firstSubscriptionLastRefresh"] = statistics.value(QStringLiteral("firstSubscriptionLastRefresh"));
    map["selectionStrategy"] = QStringLiteral("Manual");
    for (const Instance& instance : instances) {
        if (instance.profileId != profile.id)
            continue;
        const Instance* runtime = instanceRegistry_->find(instance.id);
        map["usedByInstanceName"] = instance.name;
        map["usedByCore"] = coreTypeName(instance.coreType);
        map["instanceRunning"] = runtime && runtime->state == InstanceState::Running;
        break;
    }
    return map;
}

QVariantMap ApplicationController::prepareServerMap(const Server& server) const {
    QVariantMap map;
    map["id"] = server.id.toString(QUuid::WithoutBraces);
    map["profileId"] = server.profileId.toString(QUuid::WithoutBraces);
    map["subscriptionId"] = server.subscriptionId.toString(QUuid::WithoutBraces);
    map["name"] = server.name;
    map["protocol"] = server.protocol;
    map["type"] = server.protocol.toUpper();
    map["address"] = server.address;
    map["port"] = server.port;
    map["endpoint"] = server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("Proxy chain") : QStringLiteral("%1:%2").arg(server.address).arg(server.port);
    map["settingsJson"] = server.settingsJson;
    map["enabled"] = server.enabled;
    map["pinned"] = server.pinned;
    map["sortOrder"] = server.sortOrder;
    const qint64 tcpLatency = tcpLatencyMs_.value(server.id, server.tcpLatencyMs);
    const qint64 realLatency = realLatencyMs_.value(server.id, server.realLatencyMs);
    map["latency"] = tcpLatency;
    map["realLatency"] = realLatency;
    map["ping"] = tcpLatency >= 0 ? QStringLiteral("%1 ms").arg(tcpLatency) : QStringLiteral("—");
    map["tcpResult"] = server.tcpTestResult;
    map["realResult"] = server.realTestResult;
    map["speedResult"] = server.speedTestResult;
    map["lastTestedLabel"] = server.lastTestedAtUtc;
    map["tcpTestStatus"] = server.tcpTestStatus;
    map["realTestStatus"] = server.realTestStatus;
    map["speedTestStatus"] = server.speedTestStatus;
    map["downloadSpeedMbps"] = server.downloadSpeedMbps;

    const QJsonDocument settingsDoc = QJsonDocument::fromJson(server.settingsJson.toUtf8());
    const QJsonObject settings = settingsDoc.isObject() ? settingsDoc.object() : QJsonObject{};
    const QString transport = settings.value("net").toString(
        settings.value("transport").toString(settings.value("type").toString(QStringLiteral("tcp"))));
    const QString security = settings.value("securityType").toString(
        settings.value("tls").toString(settings.value("security").toString()));
    map["transportDetails"] = transport;
    map["transportSecurity"] = security.isEmpty() ? transport : transport + QStringLiteral(" · ") + security;
    map["security"] = security;
    map["uuid"] = settings.value("uuid").toString(settings.value("id").toString());
    map["alterId"] = settings.value("alterId").toInt(settings.value("aid").toInt());
    map["network"] = settings.value("network").toString();
    map["path"] = settings.value("path").toString(settings.value("wsPath").toString());
    map["host"] = settings.value("host").toString(settings.value("wsHost").toString());
    map["tls"] = settings.value("tls").toString();
    map["sni"] = settings.value("sni").toString();
    map["fingerprint"] = settings.value("fingerprint").toString();
    map["alpn"] = settings.value("alpn").toString();
    map["flow"] = settings.value("flow").toString();
    map["publicKey"] = settings.value("publicKey").toString(settings.value("pbk").toString());
    map["shortId"] = settings.value("shortId").toString(settings.value("sid").toString());
    map["spiderX"] = settings.value("spiderX").toString(settings.value("spx").toString());

    QVariantList hopIds;
    const QJsonArray storedIds = settings.value(QStringLiteral("serverIds")).toArray();
    for (const QJsonValue& value : storedIds) {
        if (value.isString()) hopIds.append(value.toString());
    }
    map["serverIds"] = hopIds;
    map["chain"] = server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("%1 hops").arg(hopIds.size()) : QStringLiteral("—");

    QString testStatus = QStringLiteral("Not tested");
    QString lastResult = QStringLiteral("No test result");
    if (!server.speedTestResult.isEmpty() && server.speedTestResult != QStringLiteral("—")) {
        testStatus = server.downloadSpeedMbps > 0.0 ? QStringLiteral("Speed OK") : QStringLiteral("Speed failed");
        lastResult = server.speedTestResult;
    } else if (!server.realTestResult.isEmpty() && server.realTestResult != QStringLiteral("—")) {
        testStatus = realLatency >= 0 ? QStringLiteral("Real OK") : QStringLiteral("Real failed");
        lastResult = server.realTestResult;
    } else if (!server.tcpTestResult.isEmpty() && server.tcpTestResult != QStringLiteral("—")) {
        testStatus = tcpLatency >= 0 ? QStringLiteral("TCP OK") : QStringLiteral("TCP failed");
        lastResult = server.tcpTestResult;
    }
    map["testStatus"] = testStatus;
    map["testStatusPassed"] = testStatus.endsWith(QStringLiteral("OK"));
    map["lastResult"] = lastResult;
    map["lastTestResult"] = lastResult;
    map["downloadMbps"] = server.downloadSpeedMbps > 0.0 ? server.downloadSpeedMbps : QVariant();
    return map;
}


QVariantList ApplicationController::instances() const {
    return prepareInstancesModel();
}

QVariantList ApplicationController::profiles() const {
    return prepareProfilesModel();
}

QVariantMap ApplicationController::getInstanceDetails(const QUuid& instanceId) const {
    const auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value())
        return {};

    const Instance& instance = instanceOpt.value();
    QString profileName;
    if (!instance.profileId.isNull()) {
        const auto profiles = profileRepository_->profiles();
        const auto profile = std::find_if(profiles.cbegin(), profiles.cend(),
            [&](const Profile& item) { return item.id == instance.profileId; });
        if (profile != profiles.cend())
            profileName = profile->name;
    }

    QVariantMap selectedServer;
    if (!instance.serverId.isNull()) {
        const auto servers = profileRepository_->servers(instance.profileId);
        reportProfileReadError();
        if (!profileRepository_->lastError().isEmpty())
            return {};
        const auto server = std::find_if(servers.cbegin(), servers.cend(),
            [&](const Server& item) { return item.id == instance.serverId; });
        if (server != servers.cend())
            selectedServer = prepareServerMap(*server);
    }
    return prepareInstanceMap(instance, profileName, selectedServer);
}

void ApplicationController::reportProfileReadError() const
{
    const QString message = profileRepository_ ? profileRepository_->lastError() : QString();
    if (message.isEmpty()) {
        lastReportedProfileReadError_.clear();
        return;
    }
    if (message == lastReportedProfileReadError_)
        return;
    lastReportedProfileReadError_ = message;
    emit const_cast<ApplicationController*>(this)->operationCompleted(false, message);
}

QVariantList ApplicationController::getProfileServers(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    reportProfileReadError();
    QVariantList result;
    if (!profileRepository_->lastError().isEmpty()) return result;
    for (const auto& server : servers) {
        result.append(prepareServerMap(server));
    }
    return result;
}

QVariantMap ApplicationController::getAllProfileServersFromUi() const {
    QHash<QString, QVariantList> grouped;
    const auto servers = profileRepository_->allServers();
    reportProfileReadError();
    if (!profileRepository_->lastError().isEmpty()) return {};
    for (const Server& server : servers) {
        const QString profileId = server.profileId.toString(QUuid::WithoutBraces);
        grouped[profileId].append(prepareServerMap(server));
    }
    QVariantMap result;
    for (auto it = grouped.cbegin(); it != grouped.cend(); ++it)
        result.insert(it.key(), it.value());
    return result;
}

QVariantMap ApplicationController::getServerDetails(const QString& profileId, const QString& serverId) const {
    QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    reportProfileReadError();
    if (!profileRepository_->lastError().isEmpty())
        return {};
    for (const auto& server : servers) {
        if (server.id.toString(QUuid::WithoutBraces) == serverId) {
            return prepareServerMap(server);
        }
    }
    return {};
}

} // namespace coredeck
