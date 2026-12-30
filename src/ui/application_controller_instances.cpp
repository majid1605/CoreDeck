#include "ui/application_controller.h"
#include "application/instance_actions.h"
#include "application/profile_defaults.h"
#include "application/ui_preferences.h"
#include "application/instance_registry.h"
#include "application/port_allocator.h"
#include "application/instance_dependency_graph.h"
#include "core/chain_server_resolver.h"
#include "application/instance_warp_policy.h"
#include "core/core_release_manager.h"
#include "core/core_capability_registry.h"
#include "core/core_validation_command.h"
#include "core/share_link_parser.h"
#include "core/singbox_adapter.h"
#include "core/singbox_config_builder.h"
#include "core/singbox_traffic_parser.h"
#include "core/subscription_payload_decoder.h"
#include "core/xray_adapter.h"
#include "core/xray_config_builder.h"
#include "core/xray_config_importer.h"
#include "core/tor_config_builder.h"
#include "infrastructure/database_connection.h"
#include "infrastructure/database_backup_service.h"
#include "infrastructure/instance_repository.h"
#include "infrastructure/profile_repository.h"
#include "infrastructure/storage_paths.h"
#include "runtime/core_process.h"
#include "runtime/core_process_manager.h"
#include "runtime/tor_process_cleanup.h"
#include "runtime/tor_exit_check.h"
#include "runtime/process_stats.h"
#include "runtime/latency_probe.h"
#include "runtime/rotating_log.h"
#include "runtime/tor_bridge_scanner.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QClipboard>
#include <QColor>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStyleHints>
#include <QJSValue>
#include <QNetworkAccessManager>
#include <QTimeZone>
#include <QDateTime>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QMap>
#include <QSharedPointer>
#include <QTcpServer>
#include <QHostAddress>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QMetaObject>
#include <QUrl>
#include <QUuid>
#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <QCryptographicHash>
#include <QDebug>

namespace coredeck {

void ApplicationController::addInstance() {
    // Create a new instance with default values
    Instance instance;
    instance.id = QUuid::createUuid();
    const auto existingInstances = instanceRepository_->all();
    QString instanceName = QStringLiteral("Instance");
    int instanceSuffix = 1;
    while (std::any_of(existingInstances.cbegin(), existingInstances.cend(),
        [&](const Instance& existing) { return existing.name.compare(instanceName, Qt::CaseInsensitive) == 0; }))
        instanceName = QStringLiteral("Instance %1").arg(++instanceSuffix);
    instance.name = instanceName;
    instance.coreType = CoreType::Xray;
    // Profiles are workspaces, not exclusive Instance slots. Multiple
    // independent Instances may share the active Profile.
    instance.profileId = activeProfileId_.isEmpty() ? QUuid() : QUuid(activeProfileId_);
    if (!instance.profileId.isNull()) {
        const auto profiles = profileRepository_->profiles();
        const auto profile = std::find_if(profiles.cbegin(), profiles.cend(),
            [&](const Profile& item) { return item.id == instance.profileId; });
        if (profile != profiles.cend())
            applyProfileNetworkDefaults(instance, *profile);
        else
            instance.profileId = QUuid();
    }
    PortAllocator allocator;
    const auto ports = allocator.findAvailable(allManagedInstances());
    if (!ports.has_value()) {
        emit operationCompleted(false, QStringLiteral("No free local proxy port pair is available"));
        return;
    }
    instance.socksPort = ports->socks;
    instance.httpPort = ports->http;
    instance.autoStart = false;
    instance.logLevel = LogLevel::Info;

    QString registryError;
    if (!instanceRegistry_->add(instance, &registryError)) {
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Unable to register Instance: %1").arg(registryError));
        return;
    }
    if (!saveManagedInstance(instance)) {
        QString ignoredRegistryError;
        instanceRegistry_->remove(instance.id, &ignoredRegistryError);
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Failed to create instance"));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Instance created"));
    emitUiDataChanged();
}

bool ApplicationController::validateInstanceForPersistence(const Instance& candidate, QString* error) const
{
    const auto fail = [error](const QString& message) {
        if (error) *error = message;
        return false;
    };
    if (candidate.id.isNull()) return fail(QStringLiteral("Instance ID is invalid."));
    if (!profileRepository_) return fail(QStringLiteral("Profile repository is unavailable."));

    if (!candidate.serverId.isNull()) {
        if (candidate.profileId.isNull())
            return fail(QStringLiteral("A selected Server requires an assigned Profile."));
        const QList<Server> profileServers = profileRepository_->servers(candidate.profileId);
        const auto selected = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& server) { return server.id == candidate.serverId; });
        const auto previous = findManagedInstance(candidate.id);
        const bool retainingDisabledSelection = previous && previous->profileId == candidate.profileId &&
            previous->serverId == candidate.serverId;
        if (selected == profileServers.cend() || (!selected->enabled && !retainingDisabledSelection))
            return fail(QStringLiteral("The selected Server is missing, disabled, or outside the assigned Profile."));

        if (selected->enabled) {
            const auto warpServer = candidate.warpEnabled
                ? instance_warp::findManagedWarpServer(profileServers)
                : std::optional<Server>{};
            if (candidate.warpEnabled && !warpServer.has_value())
                return fail(QStringLiteral("Cloudflare WARP is enabled for this Instance, but the managed WARP server is missing from its Profile."));

            const ChainServerResolution resolution = instance_warp::resolveInstanceServers(
                profileServers, candidate, warpServer);
            if (!resolution.ok() || resolution.servers.isEmpty())
                return fail(QStringLiteral("The selected Server/Chain cannot be resolved: %1")
                    .arg(resolution.error.isEmpty() ? QStringLiteral("empty route") : resolution.error));

            if (candidate.coreType == CoreType::Xray) {
                const auto built = XrayConfigBuilder().build(candidate, resolution.servers);
                if (!built.ok) return fail(QStringLiteral("The selected route is not valid for Xray: %1").arg(built.error));
            } else if (candidate.coreType == CoreType::SingBox) {
                const auto built = SingBoxConfigBuilder().build(candidate, resolution.servers);
                if (!built.ok) return fail(QStringLiteral("The selected route is not valid for the configured sing-box runtime: %1").arg(built.error));
            } else {
                return fail(QStringLiteral("This Core type cannot use CoreDeck's Profile Server picker."));
            }
        }
    }

    QList<Instance> graphInstances = allManagedInstances();
    auto current = std::find_if(graphInstances.begin(), graphInstances.end(),
        [&](const Instance& item) { return item.id == candidate.id; });
    if (current == graphInstances.end()) graphInstances.append(candidate);
    else *current = candidate;

    QHash<QUuid, QList<QUuid>> dependencies;
    QHash<QUuid, QString> nodeErrors;
    for (const Instance& node : graphInstances) {
        if (node.serverId.isNull()) continue;
        if (node.profileId.isNull()) {
            nodeErrors.insert(node.id, QStringLiteral("An Instance with a selected Server has no Profile."));
            continue;
        }
        const auto resolved = collectServerInstanceDependencies(
            profileRepository_->servers(node.profileId), node);
        if (!resolved.error.isEmpty()) nodeErrors.insert(node.id, resolved.error);
        else dependencies.insert(node.id, resolved.instanceIds);
    }
    if (!nodeErrors.isEmpty())
        return fail(QStringLiteral("Cannot prove the updated dependency graph is safe: %1")
            .arg(nodeErrors.constBegin().value()));

    // Validate the changed Instance and every direct dependent. This catches
    // cycles introduced by changing the candidate's upstream and prevents
    // removing its route while another Instance still uses it.
    QSet<QUuid> roots{candidate.id};
    for (const Instance& node : graphInstances) {
        if (node.id != candidate.id && dependencies.value(node.id).contains(candidate.id))
            roots.insert(node.id);
    }
    for (const QUuid& root : roots) {
        const InstanceDependencyResult order =
            resolveInstanceStartOrder(graphInstances, dependencies, root, nodeErrors);
        if (!order.ok())
            return fail(QStringLiteral("The selected route would create or retain an unresolved dependency: %1").arg(order.error));
        for (const QUuid& dependencyId : order.startOrder) {
            const auto dependency = std::find_if(graphInstances.cbegin(), graphInstances.cend(),
                [&](const Instance& item) { return item.id == dependencyId; });
            if (dependency == graphInstances.cend())
                return fail(QStringLiteral("A selected route references a missing CoreDeck Instance."));
            if (dependency->coreType == CoreType::External)
                return fail(QStringLiteral("A CoreDeck Chain cannot depend on an External Instance that CoreDeck cannot start."));
            const Instance warpService = warpRuntimeAdapter();
            const bool isWarpService = !warpService.id.isNull() && dependency->id == warpService.id;
            if (dependency->coreType != CoreType::Tor && !isWarpService && dependency->serverId.isNull() &&
                dependency->rawConfig.trimmed().isEmpty())
                return fail(QStringLiteral("Upstream Instance %1 has no selected Server or raw config.").arg(dependency->name));
        }
    }
    return true;
}

QString ApplicationController::createInstanceWithSettings(const QString& name, const QString& coreType, int socksPort, int httpPort, const QString& profileId, const QString& serverId, int logLevel, bool autoStart) {
    QString normalizedCore = coreType.trimmed().toLower();
    if (normalizedCore == QStringLiteral("sing-box") || normalizedCore == QStringLiteral("sing_box"))
        normalizedCore = QStringLiteral("singbox");
    if (normalizedCore == QStringLiteral("tor")) {
        emit operationCompleted(false, QStringLiteral("Tor is a standalone service. Open the Tor page to configure it."));
        return {};
    }
    if (normalizedCore != QStringLiteral("xray") && normalizedCore != QStringLiteral("singbox")
        && normalizedCore != QStringLiteral("external") && normalizedCore != QStringLiteral("concord")) {
        emit operationCompleted(false, QStringLiteral("Unsupported Instance core type."));
        return {};
    }
    // Create a new Instance with all settings in one atomic operation
    Instance instance;
    instance.id = QUuid::createUuid();
    
    QString instanceName = name.trimmed().isEmpty() ? QStringLiteral("Instance") : name.trimmed();
    const auto existingInstances = instanceRepository_->all();
    int instanceSuffix = 1;
    QString originalName = instanceName;
    while (std::any_of(existingInstances.cbegin(), existingInstances.cend(),
        [&](const Instance& existing) { return existing.name.compare(instanceName, Qt::CaseInsensitive) == 0; })) {
        instanceName = QStringLiteral("%1 %2").arg(originalName).arg(++instanceSuffix);
    }
    instance.name = instanceName;
    
    instance.coreType = normalizedCore == QStringLiteral("xray") ? CoreType::Xray
        : normalizedCore == QStringLiteral("concord") ? CoreType::Concord
        : (normalizedCore == QStringLiteral("external") ? CoreType::External : CoreType::SingBox);

    const QUuid requestedProfileId = profileId.isEmpty() ? QUuid() : QUuid(profileId);
    if (!profileId.isEmpty() && requestedProfileId.isNull()) {
        emit operationCompleted(false, QStringLiteral("Invalid Profile identifier"));
        return {};
    }
    instance.profileId = requestedProfileId;
    if (!requestedProfileId.isNull()) {
        const auto profiles = profileRepository_->profiles();
        const auto profile = std::find_if(profiles.cbegin(), profiles.cend(),
            [&](const Profile& item) { return item.id == requestedProfileId; });
        if (profile == profiles.cend()) {
            emit operationCompleted(false, QStringLiteral("Profile not found"));
            return {};
        }
        applyProfileNetworkDefaults(instance, *profile);
    }

    // A selected Server is meaningful only inside the Instance's assigned
    // Profile. Reject stale, malformed, or cross-Profile IDs instead of
    // silently creating an Instance with no route (or a route from another
    // workspace).
    if (instance.coreType == CoreType::Concord && !serverId.trimmed().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Concord uses an imported Clash YAML profile; choose servers inside that profile, not in CoreDeck's server picker."));
        return {};
    }
    if (!serverId.trimmed().isEmpty()) {
        const QUuid serverUuid(serverId);
        if (serverUuid.isNull()) {
            emit operationCompleted(false, QStringLiteral("Invalid Server identifier"));
            return {};
        }
        if (requestedProfileId.isNull()) {
            emit operationCompleted(false, QStringLiteral("A Profile must be selected when assigning a Server"));
            return {};
        }
        const auto profileServers = profileRepository_->servers(requestedProfileId);
        const auto selectedServer = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& item) { return item.id == serverUuid; });
        if (selectedServer == profileServers.cend() || !selectedServer->enabled) {
            emit operationCompleted(false, QStringLiteral("Selected Server is missing, disabled, or does not belong to the assigned Profile"));
            return {};
        }
        const auto resolution = resolveChainServers(profileServers, *selectedServer);
        if (!resolution.ok()) {
            emit operationCompleted(false, QStringLiteral("Selected Server/Chain is not usable: %1").arg(resolution.error));
            return {};
        }
        instance.serverId = serverUuid;
        instance.chainServerIds.clear();
        QString routeError;
        if (!validateInstanceForPersistence(instance, &routeError)) {
            emit operationCompleted(false, QStringLiteral("Instance route validation failed: %1").arg(routeError));
            return {};
        }
    }

    // Validate and reserve ports
    const bool automaticPorts = socksPort == 0 && httpPort == 0;
    if (!automaticPorts && (socksPort <= 0 || httpPort <= 0 || socksPort > 45535
        || httpPort > 65535 || socksPort == httpPort)) {
        emit operationCompleted(false, QStringLiteral("Proxy ports must be distinct; SOCKS must be between 1 and 45535 and HTTP between 1 and 65535"));
        return {};
    }
    const quint16 requestedSocks = automaticPorts ? 0 : static_cast<quint16>(socksPort);
    const quint16 requestedHttp = automaticPorts ? 0 : static_cast<quint16>(httpPort);
    
    PortAllocator allocator;
    if (requestedSocks == 0 || requestedHttp == 0) {
        const auto available = allocator.findAvailable(allManagedInstances());
        if (!available.has_value()) {
            emit operationCompleted(false, QStringLiteral("No free local proxy port pair is available"));
            return {};
        }
        instance.socksPort = available->socks;
        instance.httpPort = available->http;
    } else {
        const PortPair requested{requestedSocks, requestedHttp, static_cast<quint16>(requestedSocks + 20000)};
        if (!allocator.reserveSpecific(requested, allManagedInstances(), QUuid())) {
            emit operationCompleted(false, QStringLiteral("One or more requested proxy ports are already in use"));
            return {};
        }
        instance.socksPort = requestedSocks;
        instance.httpPort = requestedHttp;
    }
    
    if (logLevel >= static_cast<int>(LogLevel::Debug) && logLevel <= static_cast<int>(LogLevel::Error))
        instance.logLevel = static_cast<LogLevel>(logLevel);
    else
        instance.logLevel = LogLevel::Info;
    
    instance.autoStart = autoStart;
    
    QString registryError;
    if (!instanceRegistry_->add(instance, &registryError)) {
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Unable to register Instance: %1").arg(registryError));
        return {};
    }
    if (!saveManagedInstance(instance)) {
        QString ignoredRegistryError;
        instanceRegistry_->remove(instance.id, &ignoredRegistryError);
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Failed to create instance: %1").arg(instanceRepository_->lastError()));
        return {};
    }
    emit operationCompleted(true, QStringLiteral("Instance created"));
    emitUiDataChanged();
    return instance.id.toString(QUuid::WithoutBraces);
}


void ApplicationController::removeInstance(const QUuid& instanceId) {
    // Tor has a dedicated lifecycle and must never be deleted as a user Instance.
    const auto managed = findManagedInstance(instanceId);
    if (managed && managed->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor is a standalone service and cannot be removed from the Instances page."));
        return;
    }
    // Get ports before removing from repository
    auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, "Instance not found");
        return;
    }
    auto instance = instanceOpt.value();
    const Instance* registered = instanceRegistry_->find(instanceId);
    if (registered && registered->state != InstanceState::Stopped && registered->state != InstanceState::Failed) {
        emit operationCompleted(false, QStringLiteral("Stop this Instance before removing it"));
        return;
    }
    QStringList dependentNames;
    const auto allServers = profileRepository_->allServers();
    QHash<QUuid, QString> profileNames;
    for (const Profile& profile : profileRepository_->profiles())
        profileNames.insert(profile.id, profile.name);
    QHash<QUuid, QList<Server>> serversByProfile;
    for (const Server& server : allServers) {
        serversByProfile[server.profileId].append(server);
        QJsonParseError parseError;
        const QJsonDocument settings = QJsonDocument::fromJson(server.settingsJson.toUtf8(), &parseError);
        if (parseError.error == QJsonParseError::NoError && settings.isObject()
            && QUuid(settings.object().value(QStringLiteral("coreDeckInstanceId")).toString()) == instanceId)
            dependentNames.append(QStringLiteral("%1 (Profile: %2)")
                .arg(server.name, profileNames.value(server.profileId)));
    }
    for (const Instance& candidate : instanceRepository_->all()) {
        if (candidate.id == instanceId || candidate.profileId.isNull() || candidate.serverId.isNull())
            continue;
        const auto dependencies = collectServerInstanceDependencies(
            serversByProfile.value(candidate.profileId), candidate);
        if (!dependencies.error.isEmpty()) {
            emit operationCompleted(false, QStringLiteral("Cannot safely remove this Instance because another Instance has an unresolved dependency graph: %1")
                .arg(dependencies.error));
            return;
        }
        if (dependencies.instanceIds.contains(instanceId) && !dependentNames.contains(candidate.name))
            dependentNames.append(candidate.name);
    }
    if (!dependentNames.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Cannot remove this Instance because it is used as a SOCKS upstream by: %1. Edit those Instances or Chains first.")
            .arg(dependentNames.join(QStringLiteral(", "))));
        return;
    }

    const quint16 socksPort = instance.socksPort;
    const quint16 httpPort = instance.httpPort;

    if (instanceRepository_->remove(instanceId)) {
        instanceRegistry_->remove(instanceId);
        coreProcessManager_->remove(instanceId);
        instanceConfigDirectories_.remove(instanceId);
        if (torControlClients_.contains(instanceId)) {
            torControlClients_.value(instanceId)->cancel();
            torControlClients_.value(instanceId)->deleteLater();
            torControlClients_.remove(instanceId);
        }
        torSmartConnectCandidates_.remove(instanceId);
        torSmartConnectIndex_.remove(instanceId);
        torSmartConnectGeneration_.remove(instanceId);
        torSmartConnectRestartPending_.remove(instanceId);
        pendingDependencyStarts_.remove(instanceId);
        pendingDependencyIds_.remove(instanceId);
        torBootstrapPercent_.remove(instanceId);
        torVerifiedExitIps_.remove(instanceId);
    torSocksVerificationScheduled_.remove(instanceId);
    torSocksVerificationAttempts_.remove(instanceId);
    torSocksVerificationRequestByInstance_.remove(instanceId);
    for (auto it = torSocksVerificationRequests_.begin(); it != torSocksVerificationRequests_.end();) {
        if (it.value() == instanceId) it = torSocksVerificationRequests_.erase(it);
        else ++it;
    }
        QDir(StoragePaths::instanceDirectory(instanceId)).removeRecursively();
        const QString removedId = instanceId.toString(QUuid::WithoutBraces);
        if (focusedInstanceId_ == removedId) {
            focusedInstanceId_.clear();
            settings_->remove(QStringLiteral("focusedInstanceId"));
            settings_->sync();
        }
        PortAllocator::release(socksPort);
        PortAllocator::release(httpPort);
        if (socksPort <= 45535) PortAllocator::release(static_cast<quint16>(socksPort + 20000));
        emit operationCompleted(true, "Instance removed");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to remove instance");
    }
}

void ApplicationController::duplicateInstance(const QUuid& instanceId) {
    const auto managed = findManagedInstance(instanceId);
    if (managed && managed->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor is a singleton service and cannot be duplicated."));
        return;
    }
    auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, "Instance not found");
        return;
    }
    auto instance = instanceOpt.value();
    instance.state = InstanceState::Stopped;
    instance.profileId = QUuid();
    instance.serverId = QUuid();
    instance.chainServerIds.clear();
    instance.autoStart = false;

    instance.id = QUuid::createUuid();
    const auto existingInstances = instanceRepository_->all();
    const QString baseName = instance.name + QStringLiteral(" (copy)");
    QString duplicateName = baseName;
    int duplicateSuffix = 1;
    while (std::any_of(existingInstances.cbegin(), existingInstances.cend(),
        [&](const Instance& existing) { return existing.name.compare(duplicateName, Qt::CaseInsensitive) == 0; }))
        duplicateName = QStringLiteral("%1 %2").arg(baseName).arg(++duplicateSuffix);
    instance.name = duplicateName;
    PortAllocator allocator;
    const auto ports = allocator.findAvailable(allManagedInstances());
    if (!ports.has_value()) {
        emit operationCompleted(false, QStringLiteral("No free local proxy port pair is available"));
        return;
    }
    instance.socksPort = ports->socks;
    instance.httpPort = ports->http;

    QString registryError;
    if (!instanceRegistry_->add(instance, &registryError)) {
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Unable to register duplicated Instance: %1").arg(registryError));
        return;
    }
    if (!saveManagedInstance(instance)) {
        QString ignoredRegistryError;
        instanceRegistry_->remove(instance.id, &ignoredRegistryError);
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Failed to duplicate instance"));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Instance duplicated"));
    emitUiDataChanged();
}


bool ApplicationController::validateInstancePortsFromUi(const QString& instanceId, int socksPort, int httpPort) {
    const QUuid id(instanceId);
    const auto instance = findManagedInstance(id);
    if (id.isNull() || !instance.has_value()) {
        emit operationCompleted(false, QStringLiteral("Instance not found."));
        return false;
    }
    if (socksPort < 1 || socksPort > 45535 || httpPort < 1 || httpPort > 65535
        || socksPort == httpPort || socksPort + 20000 == httpPort) {
        emit operationCompleted(false, QStringLiteral("Choose distinct valid SOCKS and HTTP ports. SOCKS must be 1–45535; HTTP must be 1–65535."));
        return false;
    }

    const bool portsChanged = socksPort != instance->socksPort || httpPort != instance->httpPort;
    if (!portsChanged) return true;

    const Instance* runtime = instanceRegistry_->find(id);
    if (runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed) {
        emit operationCompleted(false, QStringLiteral("Stop this Instance before changing its proxy ports."));
        return false;
    }

    PortAllocator allocator;
    const PortPair requested{static_cast<quint16>(socksPort), static_cast<quint16>(httpPort),
        static_cast<quint16>(socksPort + 20000)};
    if (!allocator.canReserveSpecific(requested, allManagedInstances(), id)) {
        emit operationCompleted(false, QStringLiteral("A requested port is already assigned to another CoreDeck Instance/service or is occupied by another application on this device. Choose unused ports."));
        return false;
    }
    return true;
}

bool ApplicationController::saveInstanceSettingsAndServerFromUi(const QString& instanceId, const QString& name, const QString& profileId, const QString& coreType, int socksPort, int httpPort, int logLevel, bool autoStart, const QString& serverId, bool restartAfterSave) {
    const QString normalizedCore = coreType.trimmed().toLower();
    if (normalizedCore == QStringLiteral("tor")) {
        emit operationCompleted(false, QStringLiteral("Tor is a standalone service and cannot be selected as an Instance core."));
        return false;
    }
    if (!normalizedCore.isEmpty() && normalizedCore != QStringLiteral("xray")
        && normalizedCore != QStringLiteral("singbox") && normalizedCore != QStringLiteral("concord")) {
        emit operationCompleted(false, QStringLiteral("Unsupported Instance core type."));
        return false;
    }

    if (const auto existing = findManagedInstance(QUuid(instanceId)); existing && existing->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor settings are managed on the Tor service page."));
        return false;
    }

    const QUuid id(instanceId);
    auto instanceOpt = findManagedInstance(id);
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, QStringLiteral("Instance not found"));
        return false;
    }
    auto instance = instanceOpt.value();
    const quint16 requestedSocks = socksPort > 0 ? static_cast<quint16>(socksPort) : instance.socksPort;
    const quint16 requestedHttp = httpPort > 0 ? static_cast<quint16>(httpPort) : instance.httpPort;
    if (socksPort < 0 || httpPort < 0 || socksPort > 65535 || httpPort > 65535 || requestedSocks == 0 || requestedHttp == 0
        || requestedSocks > 45535 || requestedSocks == requestedHttp) {
        emit operationCompleted(false, QStringLiteral("Proxy ports must be distinct; SOCKS must be between 1 and 45535 and HTTP between 1 and 65535"));
        return false;
    }
    const bool portsChanged = requestedSocks != instance.socksPort || requestedHttp != instance.httpPort;
    const QUuid requestedProfileId = profileId.isEmpty() ? QUuid() : QUuid(profileId);
    if (!profileId.isEmpty() && requestedProfileId.isNull()) {
        emit operationCompleted(false, QStringLiteral("Invalid Profile identifier"));
        return false;
    }
    if (!requestedProfileId.isNull()) {
        const auto profiles = profileRepository_->profiles();
        const bool profileExists = std::any_of(profiles.cbegin(), profiles.cend(),
            [&](const Profile& profile) { return profile.id == requestedProfileId; });
        if (!profileExists) {
            emit operationCompleted(false, QStringLiteral("Profile not found"));
            return false;
        }
    }

    const QUuid requestedServerId = serverId.trimmed().isEmpty() ? QUuid() : QUuid(serverId);
    if (!serverId.trimmed().isEmpty() && requestedServerId.isNull()) {
        emit operationCompleted(false, QStringLiteral("Invalid Server identifier"));
        return false;
    }
    if (normalizedCore == QStringLiteral("concord") && !requestedServerId.isNull()) {
        emit operationCompleted(false, QStringLiteral("Concord routes servers from its imported Clash YAML profile."));
        return false;
    }
    if (!requestedServerId.isNull()) {
        if (requestedProfileId.isNull()) {
            emit operationCompleted(false, QStringLiteral("A Profile must be selected when assigning a Server"));
            return false;
        }
        const auto profileServers = profileRepository_->servers(requestedProfileId);
        const auto selectedServer = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& server) { return server.id == requestedServerId; });
        if (selectedServer == profileServers.cend() || !selectedServer->enabled) {
            emit operationCompleted(false, QStringLiteral("Selected Server is missing, disabled, or belongs to another Profile"));
            return false;
        }
        const auto resolution = resolveChainServers(profileServers, *selectedServer);
        if (!resolution.ok()) {
            emit operationCompleted(false, QStringLiteral("Selected Server/Chain is not usable: %1").arg(resolution.error));
            return false;
        }
    }
    const bool serverChanged = requestedServerId != instance.serverId;
    const bool hasConfiguredOutbound = !instance.rawConfig.trimmed().isEmpty() || !requestedServerId.isNull();
    if (autoStart && !hasConfiguredOutbound) {
        emit operationCompleted(false, QStringLiteral("Select a server or provide a raw config before enabling auto-start"));
        return false;
    }
    const Instance* registered = instanceRegistry_->find(id);
    const bool runtimeActive = registered && (registered->state == InstanceState::Starting
        || registered->state == InstanceState::Running || registered->state == InstanceState::Stopping);
    const CoreType requestedCore = normalizedCore == QStringLiteral("xray") ? CoreType::Xray
        : normalizedCore == QStringLiteral("concord") ? CoreType::Concord : CoreType::SingBox;
    const bool runtimeSettingsChanged = portsChanged || requestedProfileId != instance.profileId
        || serverChanged || (!coreType.isEmpty() && requestedCore != instance.coreType)
        || logLevel != static_cast<int>(instance.logLevel);
    if (runtimeActive && portsChanged) {
        emit operationCompleted(false, QStringLiteral("Stop this Instance before changing its proxy ports"));
        return false;
    }
    if (runtimeActive && runtimeSettingsChanged && !restartAfterSave) {
        emit operationCompleted(false, QStringLiteral("Use Save & restart to apply Core, Profile, Server, port or log-level changes"));
        return false;
    }
    if (portsChanged) {
        PortAllocator allocator;
        const PortPair requested{requestedSocks, requestedHttp, static_cast<quint16>(requestedSocks + 20000)};
        if (!allocator.reserveSpecific(requested, allManagedInstances(), id)) {
            emit operationCompleted(false, QStringLiteral("One or more requested proxy ports are already in use"));
            return false;
        }
    }

    if (!name.trimmed().isEmpty()) instance.name = name.trimmed();
    if (instance.profileId != requestedProfileId || serverChanged) {
        instance.profileId = requestedProfileId;
        instance.serverId = requestedServerId;
        instance.chainServerIds.clear();
    }
    if (!normalizedCore.isEmpty() && requestedCore != CoreType::SingBox && instance.warpEnabled) {
        emit operationCompleted(false, QStringLiteral("Cloudflare WARP is enabled for this Instance; disable it before switching to %1.").arg(coreTypeName(requestedCore)));
        return false;
    }
    if (!normalizedCore.isEmpty()) instance.coreType = requestedCore;
    instance.socksPort = requestedSocks;
    instance.httpPort = requestedHttp;
    if (logLevel >= static_cast<int>(LogLevel::Debug) && logLevel <= static_cast<int>(LogLevel::Error))
        instance.logLevel = static_cast<LogLevel>(logLevel);
    instance.autoStart = autoStart;

    QString routeError;
    if (!validateInstanceForPersistence(instance, &routeError)) {
        if (portsChanged) {
            PortAllocator::release(requestedSocks);
            PortAllocator::release(requestedHttp);
            PortAllocator::release(static_cast<quint16>(requestedSocks + 20000));
            PortAllocator allocator;
            const PortPair previous{instanceOpt->socksPort, instanceOpt->httpPort,
                static_cast<quint16>(instanceOpt->socksPort + 20000)};
            const bool restored = allocator.reserveSpecific(previous, allManagedInstances(), id);
            Q_UNUSED(restored);
        }
        emit operationCompleted(false, QStringLiteral("Instance update rejected: %1").arg(routeError));
        return false;
    }

    const Instance previousInstance = *instanceOpt;
    const Instance* registeredBefore = instanceRegistry_->find(id);
    const bool hadRegistryEntry = registeredBefore != nullptr;
    Instance previousRegistryInstance;
    if (hadRegistryEntry) previousRegistryInstance = *registeredBefore;
    if (hadRegistryEntry) instance.state = previousRegistryInstance.state;

    QString registryError;
    const bool registryUpdated = hadRegistryEntry
        ? instanceRegistry_->update(instance, &registryError)
        : instanceRegistry_->add(instance, &registryError);
    if (!registryUpdated) {
        if (portsChanged) {
            PortAllocator::release(requestedSocks);
            PortAllocator::release(requestedHttp);
            PortAllocator::release(static_cast<quint16>(requestedSocks + 20000));
            PortAllocator allocator;
            const PortPair previous{previousInstance.socksPort, previousInstance.httpPort,
                static_cast<quint16>(previousInstance.socksPort + 20000)};
            const bool restored = allocator.reserveSpecific(previous, allManagedInstances(), id);
            Q_UNUSED(restored);
        }
        emit operationCompleted(false, QStringLiteral("Unable to update Instance registry: %1").arg(registryError));
        return false;
    }

    if (saveManagedInstance(instance)) {
        emit operationCompleted(true, QStringLiteral("Instance settings saved"));
        emitUiDataChanged();
        if (restartAfterSave && runtimeActive && runtimeSettingsChanged) restartInstance(id);
        return true;
    }

    // Keep the in-memory registry and reserved ports consistent with the
    // persisted record when the database rejects the settings update.
    if (hadRegistryEntry) {
        QString rollbackError;
        instanceRegistry_->update(previousRegistryInstance, &rollbackError);
    } else {
        QString rollbackError;
        instanceRegistry_->remove(id, &rollbackError);
    }
    if (portsChanged) {
        PortAllocator::release(requestedSocks);
        PortAllocator::release(requestedHttp);
        PortAllocator::release(static_cast<quint16>(requestedSocks + 20000));
        PortAllocator allocator;
        const PortPair previous{previousInstance.socksPort, previousInstance.httpPort,
            static_cast<quint16>(previousInstance.socksPort + 20000)};
        const bool restored = allocator.reserveSpecific(previous, allManagedInstances(), id);
        Q_UNUSED(restored);
    }
    emit operationCompleted(false, QStringLiteral("Failed to save Instance settings: %1")
        .arg(instanceRepository_ ? instanceRepository_->lastError() : QStringLiteral("repository unavailable")));
    return false;
}


bool ApplicationController::importConcordProfileFromUi(const QString& instanceId, const QUrl& fileUrl) {
    const QUuid id(instanceId);
    auto instance = findManagedInstance(id);
    if (!instance || instance->coreType != CoreType::Concord) {
        emit operationCompleted(false, QStringLiteral("Select a Concord Instance before importing a Clash profile."));
        return false;
    }
    const Instance* registered = instanceRegistry_->find(id);
    if (registered && (registered->state == InstanceState::Starting
        || registered->state == InstanceState::Running || registered->state == InstanceState::Stopping)) {
        emit operationCompleted(false, QStringLiteral("Stop the Concord Instance before replacing its Clash profile."));
        return false;
    }
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Cannot read the selected Clash YAML file: %1").arg(file.errorString()));
        return false;
    }
    if (file.size() <= 0 || file.size() > 10 * 1024 * 1024) {
        emit operationCompleted(false, QStringLiteral("Clash YAML must be between 1 byte and 10 MiB."));
        return false;
    }
    const QByteArray bytes = file.readAll();
    const QString yaml = QString::fromUtf8(bytes);
    if (yaml.trimmed().isEmpty() || yaml.contains(QChar::ReplacementCharacter)) {
        emit operationCompleted(false, QStringLiteral("The selected file is empty or is not valid UTF-8 YAML text."));
        return false;
    }
    QString normalizedYaml = yaml;
    if (!normalizedYaml.isEmpty() && normalizedYaml.front() == QChar::ByteOrderMark)
        normalizedYaml.remove(0, 1);
    // CoreDeck owns the local listener ports. Convert a Clash mixed-port profile
    // into distinct SOCKS/HTTP listeners and bind the management API to the
    // already-reserved per-Instance loopback API port.
    normalizedYaml.remove(QRegularExpression(QStringLiteral("(?m)^mixed-port\\s*:[^\\r\\n]*(?:\\r?\\n|$)")));
    QString injectedKeys;
    const auto setRootScalar = [&normalizedYaml, &injectedKeys](const QString& key, const QString& value) {
        const QRegularExpression expression(
            QStringLiteral("(?m)^%1\\s*:[^\\r\\n]*$").arg(QRegularExpression::escape(key)));
        if (expression.match(normalizedYaml).hasMatch())
            normalizedYaml.replace(expression, key + QStringLiteral(": ") + value);
        else
            injectedKeys += key + QStringLiteral(": ") + value + QLatin1Char('\n');
    };
    setRootScalar(QStringLiteral("port"), QString::number(instance->httpPort));
    setRootScalar(QStringLiteral("socks-port"), QString::number(instance->socksPort));
    setRootScalar(QStringLiteral("external-controller"),
                  QStringLiteral("127.0.0.1:%1").arg(instance->socksPort + 20000));
    setRootScalar(QStringLiteral("bind-address"), QStringLiteral("127.0.0.1"));
    if (!injectedKeys.isEmpty()) {
        qsizetype documentStart = 0;
        if (normalizedYaml.startsWith(QStringLiteral("---"))) {
            const qsizetype separatorEnd = normalizedYaml.indexOf(QLatin1Char('\n'));
            if (separatorEnd >= 0) documentStart = separatorEnd + 1;
            else {
                normalizedYaml += QLatin1Char('\n');
                documentStart = normalizedYaml.size();
            }
        }
        normalizedYaml.insert(documentStart, injectedKeys);
    }
    instance->rawConfig = normalizedYaml;
    instance->profileId = {};
    instance->serverId = {};
    instance->chainServerIds.clear();
    if (!saveManagedInstance(*instance)) {
        emit operationCompleted(false, QStringLiteral("Could not save the imported Clash profile: %1")
            .arg(instanceRepository_ ? instanceRepository_->lastError() : QStringLiteral("storage unavailable")));
        return false;
    }
    emit operationCompleted(true, QStringLiteral("Clash YAML imported. Concord will validate it before starting."));
    emitUiDataChanged();
    return true;
}


} // namespace coredeck
