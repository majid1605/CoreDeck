#include "ui/application_controller.h"
#include "application/instance_actions.h"
#include "application/connection_intelligence.h"
#include "application/profile_defaults.h"
#include "application/ui_preferences.h"
#include "application/instance_registry.h"
#include "application/port_allocator.h"
#include "application/instance_dependency_graph.h"
#include "core/chain_server_resolver.h"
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

void ApplicationController::addServer(const QString& profileId, const QString& protocol) {
    Server server;
    server.id = QUuid::createUuid();
    server.profileId = QUuid(profileId);
    server.name = generateUniqueServerName("Server", profileId);
    server.protocol = protocol;
    server.address = "";
    server.port = 0;
    server.settingsJson = "{}";
    server.enabled = true;
    server.pinned = false;

    if (profileRepository_->saveServer(server)) {
        emit operationCompleted(true, "Server added");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to add server");
    }
}


void ApplicationController::removeServer(const QString& profileId, const QString& serverId) {
    const QVariantMap impact = serverDeletionImpactFromUi(profileId, serverId);
    if (!impact.value(QStringLiteral("allowed")).toBool()) {
        emit operationCompleted(false, impact.value(QStringLiteral("message")).toString());
        return;
    }
    const QUuid serverUuid(serverId);
    if (serverUuid.isNull() || !profileRepository_->removeServer(serverUuid)) {
        emit operationCompleted(false, QStringLiteral("Failed to remove server"));
        return;
    }

    // Remove deleted hops from saved chain servers so their editor never shows stale IDs.
    for (const auto& profile : profileRepository_->profiles()) {
        auto servers = profileRepository_->servers(profile.id);
        for (auto& candidate : servers) {
            if (candidate.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0)
                continue;
            const QJsonDocument document = QJsonDocument::fromJson(candidate.settingsJson.toUtf8());
            if (!document.isObject()) continue;
            QJsonObject settings = document.object();
            const QJsonArray oldHops = settings.value(QStringLiteral("serverIds")).toArray();
            QJsonArray remainingHops;
            bool changed = false;
            for (const QJsonValue& hop : oldHops) {
                if (hop.toString() == serverUuid.toString(QUuid::WithoutBraces)) {
                    changed = true;
                    continue;
                }
                remainingHops.append(hop);
            }
            if (!changed) continue;
            settings.insert(QStringLiteral("serverIds"), remainingHops);
            candidate.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
            if (remainingHops.isEmpty()) candidate.enabled = false;
            profileRepository_->saveServer(candidate);
        }
    }

    // Clear all direct and legacy-chain references to the deleted server.
    for (auto instance : instanceRepository_->all()) {
        bool changed = false;
        if (instance.serverId == serverUuid) {
            instance.serverId = QUuid();
            instance.chainServerIds.clear();
            changed = true;
        } else if (instance.chainServerIds.removeAll(serverUuid) > 0) {
            changed = true;
        }
        if (changed && saveManagedInstance(instance) && instanceRegistry_)
            instanceRegistry_->update(instance);
    }

    emit operationCompleted(true, QStringLiteral("Server removed"));
    emitUiDataChanged();
}


QString ApplicationController::autoSelectBestServerForInstanceFromUi(const QString& instanceId)
{
    const QUuid id(instanceId);
    if (id.isNull()) {
        emit operationCompleted(false, QStringLiteral("Select a valid Instance first."));
        return {};
    }
    const auto managed = findManagedInstance(id);
    const Instance* registered = instanceRegistry_ ? instanceRegistry_->find(id) : nullptr;
    if (!managed || !registered || managed->coreType == CoreType::Tor ||
        (managed->coreType != CoreType::Xray && managed->coreType != CoreType::SingBox)) {
        emit operationCompleted(false, QStringLiteral("Automatic selection is available for Xray and sing-box Instances only."));
        return {};
    }
    if (registered->state == InstanceState::Running || registered->state == InstanceState::Starting ||
        registered->state == InstanceState::Stopping) {
        emit operationCompleted(false, QStringLiteral("Stop the Instance before changing its selected server."));
        return {};
    }

    const QList<Server> profileServers = profileRepository_->servers(managed->profileId);
    if (profileServers.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("The selected Profile has no servers."));
        return {};
    }

    CoreCapabilityRegistry capabilities = CoreCapabilityRegistry::forCore(managed->coreType);
    if (managed->coreType == CoreType::SingBox) {
        const bool lxVerified = getCoreStatusFromUi().value(QStringLiteral("singBoxLxVerified")).toBool();
        capabilities = CoreCapabilityRegistry::forSingBoxRuntime(lxVerified);
    }

    SingBoxRuntimeInfo selectedSingBoxRuntime;
    bool useSingBoxLx = false;
    if (managed->coreType == CoreType::SingBox && settings_ &&
        settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool()) {
        useSingBoxLx = true;
        const QString executable = SingBoxAdapter().findExecutable(QCoreApplication::applicationDirPath());
        selectedSingBoxRuntime = SingBoxRuntimeInfo::probe(executable);
        if (!selectedSingBoxRuntime.valid || !selectedSingBoxRuntime.singBoxLx) {
            emit operationCompleted(false, QStringLiteral("The selected sing-box-lx runtime is not verified: %1")
                .arg(selectedSingBoxRuntime.error));
            return {};
        }
    }
    const SingBoxConfigBuilder singBoxBuilder(useSingBoxLx
        ? SingBoxConfigBuilder::RuntimeProbe([selectedSingBoxRuntime] { return selectedSingBoxRuntime; })
        : SingBoxConfigBuilder::RuntimeProbe{});

    QList<Server> eligible;
    for (const Server& candidate : profileServers) {
        if (!candidate.enabled) continue;
        const ChainServerResolution resolution = resolveChainServers(profileServers, candidate);
        if (!resolution.ok()) continue;

        bool supported = true;
        for (const Server& hop : resolution.servers) {
            if (!capabilities.protocols.contains(CoreCapabilityRegistry::normalizeProtocol(hop.protocol))) {
                supported = false;
                break;
            }
        }
        if (!supported) continue;

        Instance candidateInstance = *managed;
        candidateInstance.serverId = candidate.id;
        candidateInstance.chainServerIds.clear();
        const ServerInstanceDependencies dependencies =
            collectServerInstanceDependencies(profileServers, candidateInstance);
        if (!dependencies.error.isEmpty() || dependencies.instanceIds.contains(id)) continue;
        bool dependenciesExist = true;
        for (const QUuid& dependencyId : dependencies.instanceIds) {
            if (!findManagedInstance(dependencyId).has_value()) {
                dependenciesExist = false;
                break;
            }
        }
        if (!dependenciesExist) continue;

        const auto built = managed->coreType == CoreType::Xray
            ? XrayConfigBuilder().build(candidateInstance, resolution.servers)
            : singBoxBuilder.build(candidateInstance, resolution.servers);
        if (!built.ok) continue;
        eligible.append(candidate);
    }

    const QVector<RankedServer> ranked = ConnectionIntelligence::rankServers(eligible);
    if (ranked.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("No compatible server has a recent successful Real Tunnel test. Run Real Test for the Profile servers first."));
        return {};
    }

    Instance updated = *managed;
    updated.state = registered->state;
    updated.serverId = ranked.first().server.id;
    updated.chainServerIds.clear();
    if (!saveManagedInstance(updated)) {
        emit operationCompleted(false, QStringLiteral("Unable to save the automatically selected server."));
        return {};
    }
    instanceRegistry_->update(updated);
    emit operationCompleted(true, QStringLiteral("Selected %1 — %2 (score %3).")
        .arg(ranked.first().server.name, ranked.first().explanation)
        .arg(ranked.first().score, 0, 'f', 1));
    emitUiDataChanged();
    return updated.serverId.toString(QUuid::WithoutBraces);
}


} // namespace coredeck
