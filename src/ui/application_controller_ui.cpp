#include "ui/application_controller.h"
#include "application/instance_actions.h"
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
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>

namespace coredeck {

// Instance management (UI variants)
// ========================================================================

void ApplicationController::addInstanceFromUi() {
    addInstance();
}

QString ApplicationController::createInstanceWithSettingsFromUi(const QString& name, const QString& coreType, int socksPort, int httpPort, const QString& profileId, const QString& serverId, int logLevel, bool autoStart) {
    return createInstanceWithSettings(name, coreType, socksPort, httpPort, profileId, serverId, logLevel, autoStart);
}

void ApplicationController::editInstanceFromUi(const QString& instanceId) {
    Q_UNUSED(instanceId);
    // Handled by QML dialog
}

void ApplicationController::removeInstanceFromUi(const QString& instanceId) {
    removeInstance(QUuid(instanceId));
}

void ApplicationController::duplicateInstanceFromUi(const QString& instanceId) {
    duplicateInstance(QUuid(instanceId));
}

void ApplicationController::startInstanceFromUi(const QString& instanceId) {
    startInstance(QUuid(instanceId));
}

void ApplicationController::stopInstanceFromUi(const QString& instanceId) {
    stopInstance(QUuid(instanceId));
}

void ApplicationController::restartInstanceFromUi(const QString& instanceId) {
    restartInstance(QUuid(instanceId));
}

void ApplicationController::toggleAutoStartFromUi(const QString& instanceId) {
    toggleAutoStart(QUuid(instanceId));
}

void ApplicationController::stopAllInstancesFromUi() {
    stopAllInstances();
}

QVariantMap ApplicationController::getInstanceDetailsFromUi(const QString& instanceId) const {
    return getInstanceDetails(QUuid(instanceId));
}

void ApplicationController::openConfigEditorFromUi(const QString& instanceId, const QString& mode) {
    configEditorInstanceId_ = instanceId;
    configEditorMode_ = mode;
    configEditorText_.clear();

    const auto instanceOpt = findManagedInstance(QUuid(instanceId));
    if (instanceOpt.has_value() && instanceOpt->coreType == CoreType::Tor) {
        configEditorValid_ = false;
        configEditorStatus_ = QStringLiteral("Tor configuration is managed through Tor settings; JSON core config editing is not supported.");
        emit operationCompleted(false, configEditorStatus_);
        emitUiDataChanged();
        return;
    }
    QString buildError;
    bool generatedSuccessfully = false;
    bool loadedRawOverride = false;
    if (instanceOpt.has_value()) {
        const Instance& instance = instanceOpt.value();
        if (mode == QStringLiteral("raw") && !instance.rawConfig.trimmed().isEmpty()) {
            configEditorText_ = instance.rawConfig;
            loadedRawOverride = true;
        } else {
            const auto profileServers = profileRepository_->servers(instance.profileId);
            const ServerMaterializer materializeInstanceSocks = [this, currentInstanceId = instance.id](Server& server, QString* error) {
                QJsonParseError parseError;
                const QJsonDocument settings = QJsonDocument::fromJson(
                    server.settingsJson.trimmed().isEmpty() ? QByteArrayLiteral("{}") : server.settingsJson.toUtf8(),
                    &parseError);
                if (parseError.error != QJsonParseError::NoError || !settings.isObject()) {
                    if (error) *error = QStringLiteral("SOCKS server settings are invalid JSON.");
                    return false;
                }
                const QString reference = settings.object().value(QStringLiteral("coreDeckInstanceId")).toString().trimmed();
                if (reference.isEmpty()) return true;
                const QUuid targetId(reference);
                if (targetId.isNull() || targetId == currentInstanceId) {
                    if (error) *error = QStringLiteral("The CoreDeck Instance SOCKS reference is invalid or circular.");
                    return false;
                }
                const auto target = findManagedInstance(targetId);
                if (!target) {
                    if (error) *error = QStringLiteral("The referenced CoreDeck SOCKS Instance no longer exists.");
                    return false;
                }
                server.protocol = QStringLiteral("socks");
                server.address = QStringLiteral("127.0.0.1");
                server.port = target->socksPort;
                return true;
            };
            const auto resolution = resolveInstanceServers(profileServers, instance, materializeInstanceSocks);
            QList<Server> chain = resolution.servers;
            if (!resolution.ok())
                buildError = resolution.error;
            if (buildError.isEmpty()) {
                if (instance.coreType == CoreType::Xray) {
                    const XrayConfigBuilder builder;
                    const XrayConfigBuildResult result = builder.build(instance, chain);
                    generatedSuccessfully = result.ok;
                    buildError = result.error;
                    if (result.ok) configEditorText_ = QString::fromUtf8(result.document.toJson(QJsonDocument::Indented));
                } else {
                    const SingBoxConfigBuilder builder;
                    const SingBoxConfigBuildResult result = builder.build(instance, chain);
                    generatedSuccessfully = result.ok;
                    buildError = result.error;
                    if (result.ok) configEditorText_ = QString::fromUtf8(result.document.toJson(QJsonDocument::Indented));
                }
            }
        }
    } else {
        buildError = tr("Instance not found");
    }

    if (configEditorText_.isEmpty())
        configEditorText_ = QStringLiteral("{}");

    validateConfigEditorFromUi();
    if (!loadedRawOverride && !generatedSuccessfully && !buildError.isEmpty()) {
        configEditorStatus_ = buildError;
        configEditorValid_ = false;
    } else if (generatedSuccessfully) {
        configEditorStatus_ = tr("Generated from instance settings");
    }
    emitUiDataChanged();
}

void ApplicationController::saveInstanceSettingsFromUi(const QString& instanceId, const QString& name, const QString& profileId, const QString& coreType, int socksPort, int httpPort, int logLevel, bool autoStart, bool restartAfterSave) {
    const auto current = findManagedInstance(QUuid(instanceId));
    const QUuid requestedProfileId(profileId);
    const QString selectedServerId = current && current->profileId == requestedProfileId
        ? current->serverId.toString(QUuid::WithoutBraces) : QString();
    saveInstanceSettingsAndServerFromUi(instanceId, name, profileId, coreType, socksPort,
        httpPort, logLevel, autoStart, selectedServerId, restartAfterSave);
}

bool ApplicationController::saveInstanceSettingsAndServerFromUi(const QString& instanceId, const QString& name, const QString& profileId, const QString& coreType, int socksPort, int httpPort, int logLevel, bool autoStart, const QString& serverId, bool restartAfterSave) {
    const QString normalizedCore = coreType.trimmed().toLower();
    if (normalizedCore == QStringLiteral("tor")) {
        emit operationCompleted(false, QStringLiteral("Tor is a standalone service and cannot be selected as an Instance core."));
        return false;
    }
    if (!normalizedCore.isEmpty() && normalizedCore != QStringLiteral("xray")
        && normalizedCore != QStringLiteral("singbox")) {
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
    if (socksPort > 65535 || httpPort > 65535 || requestedSocks == 0 || requestedHttp == 0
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
    const CoreType requestedCore = normalizedCore == QStringLiteral("xray") ? CoreType::Xray : CoreType::SingBox;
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
    if (!normalizedCore.isEmpty()) instance.coreType = requestedCore;
    instance.socksPort = requestedSocks;
    instance.httpPort = requestedHttp;
    if (logLevel >= static_cast<int>(LogLevel::Debug) && logLevel <= static_cast<int>(LogLevel::Error))
        instance.logLevel = static_cast<LogLevel>(logLevel);
    instance.autoStart = autoStart;

    if (saveManagedInstance(instance)) {
        if (const Instance* registered = instanceRegistry_->find(id)) {
            instance.state = registered->state;
            instanceRegistry_->update(instance);
        } else {
            instanceRegistry_->add(instance);
        }
        emit operationCompleted(true, QStringLiteral("Instance settings saved"));
        emitUiDataChanged();
        if (restartAfterSave && runtimeActive && runtimeSettingsChanged) restartInstance(id);
        return true;
    } else {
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
        emit operationCompleted(false, QStringLiteral("Failed to save Instance settings: %1")
            .arg(instanceRepository_ ? instanceRepository_->lastError() : QStringLiteral("repository unavailable")));
        return false;
    }
}
void ApplicationController::selectInstanceFromUi(const QString& instanceId) {
    const auto selected = findManagedInstance(QUuid(instanceId));
    if (selected && selected->coreType == CoreType::Tor) return;

    const QUuid id(instanceId);
    if (id.isNull()) return;
    const auto instance = findManagedInstance(id);
    if (!instance.has_value()) return;
    const QString profileId = instance->profileId.toString(QUuid::WithoutBraces);
    if (focusedInstanceId_ == instanceId && activeProfileId_ == profileId) return;
    focusedInstanceId_ = instanceId;
    activeProfileId_ = profileId;
    settings_->setValue("focusedInstanceId", focusedInstanceId_);
    settings_->setValue("activeProfileId", activeProfileId_);
    settings_->sync();
    emitUiDataChanged();
}

void ApplicationController::selectProfileForInstanceFromUi(const QString& profileId) {
    selectProfileForInstanceFromUi(focusedInstanceId_, profileId);
}

void ApplicationController::selectProfileForInstanceFromUi(const QString& instanceId, const QString& profileId) {
    const QUuid instanceUuid(instanceId);
    const QUuid profileUuid(profileId);
    if (instanceUuid.isNull() || profileUuid.isNull()) return;
    auto instanceOpt = findManagedInstance(instanceUuid);
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, QStringLiteral("Instance not found"));
        return;
    }
    const auto profiles = profileRepository_->profiles();
    const auto profile = std::find_if(profiles.cbegin(), profiles.cend(),
        [&](const Profile& item) { return item.id == profileUuid; });
    if (profile == profiles.cend()) {
        emit operationCompleted(false, QStringLiteral("Profile not found"));
        return;
    }

    auto instance = instanceOpt.value();
    const bool profileChanged = instance.profileId != profileUuid;
    if (profileChanged)
        applyProfileNetworkDefaults(instance, *profile);
    instance.profileId = profileUuid;
    const auto servers = profileRepository_->servers(profileUuid);
    const bool selectedServerExists = std::any_of(servers.cbegin(), servers.cend(),
        [&](const Server& server) { return server.id == instance.serverId; });
    if (!selectedServerExists)
        instance.serverId = QUuid();
    // Never carry a copied hop list across Profile changes. A selected Chain
    // must exist as a Server record in the newly assigned Profile.
    instance.chainServerIds.clear();

    if (!saveManagedInstance(instance)) {
        emit operationCompleted(false, QStringLiteral("Unable to update Instance profile"));
        return;
    }
    if (instanceUuid.toString(QUuid::WithoutBraces) == focusedInstanceId_) {
        activeProfileId_ = profileId;
        settings_->setValue("activeProfileId", activeProfileId_);
        settings_->sync();
    }
    emit operationCompleted(true, QStringLiteral("Instance profile updated"));
    emitUiDataChanged();
}

// ========================================================================
// Profile management
// ========================================================================

void ApplicationController::addProfileFromUi() {
    addProfile();
}


void ApplicationController::editProfileFromUi(const QString& profileId) {
    Q_UNUSED(profileId);
    // Handled by QML dialog
}

void ApplicationController::removeProfileFromUi(const QString& profileId) {
    removeProfile(profileId);
}

void ApplicationController::deleteProfileFromUi(const QString& profileId) {
    removeProfile(profileId);
}

void ApplicationController::exportProfileFromUi(const QString& profileId, const QUrl& fileUrl) {
    const QUuid id(profileId);
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    if (id.isNull() || path.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Select a Profile and a local export file"));
        return;
    }
    const QJsonDocument archive = profileRepository_->exportProfile(id);
    if (archive.isNull()) {
        emit operationCompleted(false, QStringLiteral("Unable to export Profile: %1").arg(profileRepository_->lastError()));
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Unable to create export file: %1").arg(file.errorString()));
        return;
    }
    const QByteArray data = archive.toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size() || !file.commit()) {
        emit operationCompleted(false, QStringLiteral("Unable to finish Profile export: %1").arg(file.errorString()));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Profile exported"));
}

void ApplicationController::duplicateProfileFromUi(const QString& profileId) {
    duplicateProfile(profileId);
}

void ApplicationController::renameProfileFromUi(const QString& profileId, const QString& newName) {
    renameProfile(profileId, newName);
}

QVariantMap ApplicationController::getProfileDetailsFromUi(const QString& profileId) const {
    return getProfileDetails(profileId);
}

QString ApplicationController::getProfileName(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto profiles = profileRepository_->profiles();
    for (const auto& profile : profiles) {
        if (profile.id == profileUuid) {
            return profile.name;
        }
    }
    return QString();
}

// ========================================================================
// Server management
// ========================================================================

void ApplicationController::addServerFromUi(const QString& profileId, const QString& protocol, const QString& name, const QString& address, int port, const QString& settingsJson) {
    QUuid profileUuid(profileId);
    Server server;
    server.id = QUuid::createUuid();
    server.profileId = profileUuid;
    server.protocol = protocol;
    server.name = name;
    server.address = address;
    server.port = port;
    server.settingsJson = settingsJson;
    server.enabled = true;
    server.pinned = false;
    server.sortOrder = profileRepository_->servers(profileUuid).size();
    
    if (profileRepository_->saveServer(server)) {
        emit operationCompleted(true, "Server added");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to add server");
    }
}

void ApplicationController::updateServerFromUi(const QString& profileId, const QString& serverId, const QVariantMap& serverData) {
    QUuid profileUuid(profileId);
    QUuid serverUuid(serverId);
    auto servers = profileRepository_->servers(profileUuid);
    Server* foundServer = nullptr;
    for (auto& server : servers) {
        if (server.id == serverUuid) {
            foundServer = &server;
            break;
        }
    }
    if (!foundServer) {
        emit operationCompleted(false, "Server not found");
        return;
    }
    
    if (serverData.contains("name")) foundServer->name = serverData["name"].toString();
    if (serverData.contains("protocol")) foundServer->protocol = serverData["protocol"].toString();
    if (serverData.contains("address")) foundServer->address = serverData["address"].toString();
    if (serverData.contains("port")) foundServer->port = serverData["port"].toInt();
    if (serverData.contains("settingsJson")) foundServer->settingsJson = serverData["settingsJson"].toString();
    if (serverData.contains("enabled")) foundServer->enabled = serverData["enabled"].toBool();
    if (serverData.contains("pinned")) foundServer->pinned = serverData["pinned"].toBool();
    
    if (profileRepository_->saveServer(*foundServer)) {
        emit operationCompleted(true, "Server updated");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to update server");
    }
}

void ApplicationController::importServersFromUi(const QString& profileId, const QVariantList& servers) {
    QUuid profileUuid(profileId);
    int count = 0;
    for (const auto& serverData : servers) {
        QVariantMap map = serverData.toMap();
        Server server;
        server.id = QUuid::createUuid();
        server.profileId = profileUuid;
        server.name = map["name"].toString();
        server.protocol = map["protocol"].toString();
        server.address = map["address"].toString();
        server.port = map["port"].toInt();
        server.settingsJson = map["settingsJson"].toString();
        server.enabled = map["enabled"].toBool();
        server.pinned = map["pinned"].toBool();
        server.sortOrder = profileRepository_->servers(profileUuid).size() + count;
        
        if (profileRepository_->saveServer(server)) {
            count++;
        }
    }
    emit operationCompleted(true, QString("Imported %1 servers").arg(count));
    emitUiDataChanged();
}

void ApplicationController::removeServerFromUi(const QString& profileId, const QString& serverId) {
    removeServer(profileId, serverId);
}


void ApplicationController::removeDuplicateServersFromUi(const QString& profileId) {
    const QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    std::stable_sort(servers.begin(), servers.end(), [](const Server& left, const Server& right) {
        if (left.pinned != right.pinned) return left.pinned;
        if (left.pinnedOrder != right.pinnedOrder) return left.pinnedOrder < right.pinnedOrder;
        return left.sortOrder < right.sortOrder;
    });

    QSet<QString> seen;
    QStringList duplicates;
    for (const Server& server : servers) {
        const QJsonDocument document = QJsonDocument::fromJson(server.settingsJson.toUtf8());
        const QString normalizedSettings = document.isObject()
            ? QString::fromUtf8(QJsonDocument(document.object()).toJson(QJsonDocument::Compact))
            : server.settingsJson.trimmed();
        const QString signature = QStringLiteral("%1|%2|%3|%4")
            .arg(server.protocol.trimmed().toLower(), server.address.trimmed().toLower())
            .arg(server.port).arg(normalizedSettings);
        if (seen.contains(signature)) duplicates.append(server.id.toString(QUuid::WithoutBraces));
        else seen.insert(signature);
    }

    QList<QUuid> ids;
    for (const QString& id : duplicates) ids.append(QUuid(id));
    const int removed = bulkRemove(profileId, ids);
    emit operationCompleted(false, QStringLiteral("Removed %1 of %2 duplicate servers").arg(removed).arg(ids.size()));
    emitUiDataChanged();
}

void ApplicationController::removeTestedInvalidServersFromUi(const QString& profileId) {
    const QUuid profileUuid(profileId);
    const auto servers = profileRepository_->servers(profileUuid);
    QStringList invalid;
    for (const Server& server : servers) {
        if (server.protocol == QStringLiteral("chain")) continue;
        // Only an explicit failed result counts; untested servers hold "—" and are always kept.
        const auto done = [](const QString& r) { return !r.isEmpty() && r != QStringLiteral("—"); };
        const bool tcpFailed = done(server.tcpTestResult) && server.tcpLatencyMs < 0;
        const bool realOk = done(server.realTestResult) && server.realLatencyMs >= 0;
        if (tcpFailed && !realOk) invalid.append(server.id.toString(QUuid::WithoutBraces));
    }

    QList<QUuid> ids;
    for (const QString& id : invalid) ids.append(QUuid(id));
    bulkRemove(profileId, ids);emit operationCompleted(true, QStringLiteral("Removed %1 tested invalid servers").arg(invalid.size()));
    emitUiDataChanged();
}

void ApplicationController::toggleServerEnabledFromUi(const QString& profileId, const QString& serverId, bool enabled) {
    toggleServerEnabled(profileId, serverId, enabled);
}

void ApplicationController::pinServerFromUi(const QString& profileId, const QString& serverId, bool pinned) {
    pinServer(profileId, serverId, pinned);
}

void ApplicationController::toggleServerPinnedFromUi(const QString& profileId, const QString& serverId) {
    const QVariantMap server = getServerDetailsFromUi(profileId, serverId);
    if (server.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Server not found"));
        return;
    }
    pinServer(profileId, serverId, !server.value("pinned").toBool());
}

void ApplicationController::duplicateServerFromUi(const QString& profileId, const QString& serverId) {
    const QUuid profileUuid(profileId);
    const QUuid serverUuid(serverId);
    auto servers = profileRepository_->servers(profileUuid);
    const auto source = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& server) { return server.id == serverUuid; });
    if (source == servers.cend()) {
        emit operationCompleted(false, QStringLiteral("Server not found"));
        return;
    }
    Server copy = *source;
    copy.id = QUuid::createUuid();
    copy.name = generateUniqueServerName(source->name + QStringLiteral(" (copy)"), profileId);
    copy.pinned = false;
    copy.pinnedOrder = 0;
    copy.sortOrder = servers.size();
    if (profileRepository_->saveServer(copy)) {
        emit operationCompleted(true, QStringLiteral("Server duplicated"));
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, QStringLiteral("Unable to duplicate server"));
    }
}

void ApplicationController::moveServerFromUi(const QString& profileId, const QString& serverId, const QString& direction) {
    auto servers = profileRepository_->servers(QUuid(profileId));
    std::sort(servers.begin(), servers.end(), [](const Server& a, const Server& b) { return a.sortOrder < b.sortOrder; });
    const QUuid id(serverId);
    const auto it = std::find_if(servers.begin(), servers.end(), [&](const Server& server) { return server.id == id; });
    if (it == servers.end()) return;
    const auto index = std::distance(servers.begin(), it);
    const auto target = direction == QStringLiteral("up") ? index - 1 : index + 1;
    if (target < 0 || target >= static_cast<decltype(target)>(servers.size())) return;
    std::swap(servers[static_cast<size_t>(index)].sortOrder, servers[static_cast<size_t>(target)].sortOrder);
    if (profileRepository_->saveServer(servers[static_cast<size_t>(index)])
        && profileRepository_->saveServer(servers[static_cast<size_t>(target)])) {
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, QStringLiteral("Unable to reorder servers"));
    }
}

void ApplicationController::moveServerToProfileFromUi(const QString& sourceProfileId, const QString& serverId, const QString& targetProfileId) {
    const QUuid sourceId(sourceProfileId);
    const QUuid targetId(targetProfileId);
    const QUuid serverUuid(serverId);
    if (sourceId.isNull() || targetId.isNull() || serverUuid.isNull() || sourceId == targetId) return;

    const auto sourceServers = profileRepository_->servers(sourceId);
    const auto selected = std::find_if(sourceServers.cbegin(), sourceServers.cend(),
        [&](const Server& server) { return server.id == serverUuid; });
    if (selected == sourceServers.cend()) {
        emit operationCompleted(false, QStringLiteral("Server not found in the source profile"));
        return;
    }

    QList<Server> allServers;
    for (const auto& profile : profileRepository_->profiles()) {
        const auto servers = profileRepository_->servers(profile.id);
        for (const auto& server : servers) allServers.append(server);
    }

    // Move the complete connected chain dependency group, not a single hop
    // that would leave another profile with a broken chain.
    QSet<QUuid> moveIds;
    moveIds.insert(serverUuid);
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Server& candidate : allServers) {
            if (candidate.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0)
                continue;
            const QJsonDocument document = QJsonDocument::fromJson(candidate.settingsJson.toUtf8());
            const QJsonArray hops = document.object().value(QStringLiteral("serverIds")).toArray();
            const bool isMovingChain = moveIds.contains(candidate.id);
            const bool dependsOnMovingHop = std::any_of(hops.cbegin(), hops.cend(),
                [&](const QJsonValue& hop) { return moveIds.contains(QUuid(hop.toString())); });
            if (!isMovingChain && !dependsOnMovingHop) continue;
            if (!moveIds.contains(candidate.id)) {
                moveIds.insert(candidate.id);
                changed = true;
            }
            for (const QJsonValue& hop : hops) {
                const QUuid hopId(hop.toString());
                if (!hopId.isNull() && !moveIds.contains(hopId)) {
                    moveIds.insert(hopId);
                    changed = true;
                }
            }
        }
    }

    QSet<QUuid> availableIds;
    for (const Server& server : allServers) availableIds.insert(server.id);
    for (const QUuid& id : moveIds) {
        if (!availableIds.contains(id)) {
            emit operationCompleted(false, QStringLiteral("A chain dependency is missing; repair the chain before moving it"));
            return;
        }
    }

    int nextSortOrder = profileRepository_->servers(targetId).size();
    for (Server server : allServers) {
        if (!moveIds.contains(server.id) || server.profileId == targetId) continue;
        server.profileId = targetId;
        server.sortOrder = nextSortOrder++;
        server.pinned = false;
        server.pinnedOrder = 0;
        if (!profileRepository_->saveServer(server)) {
            emit operationCompleted(false, QStringLiteral("A chain dependency could not be moved; check the profile data"));
            return;
        }
    }

    for (auto instance : instanceRepository_->all()) {
        bool update = false;
        if (moveIds.contains(instance.serverId)) {
            instance.profileId = targetId;
            instance.chainServerIds.clear();
            update = true;
        } else if (!instance.chainServerIds.isEmpty()) {
            const bool referencesMoved = std::any_of(instance.chainServerIds.cbegin(), instance.chainServerIds.cend(),
                [&](const QUuid& id) { return moveIds.contains(id); });
            if (referencesMoved) {
                const bool allMoved = std::all_of(instance.chainServerIds.cbegin(), instance.chainServerIds.cend(),
                    [&](const QUuid& id) { return moveIds.contains(id); });
                if (allMoved) instance.profileId = targetId;
                else {
                    instance.chainServerIds.clear();
                    instance.serverId = QUuid();
                }
                update = true;
            }
        }
        if (update && saveManagedInstance(instance)
            && instance.id.toString(QUuid::WithoutBraces) == focusedInstanceId_) {
            activeProfileId_ = targetId.toString(QUuid::WithoutBraces);
            settings_->setValue("activeProfileId", activeProfileId_);
            settings_->sync();
        }
    }

    emit operationCompleted(true, QStringLiteral("Server and its chain dependencies moved to Profile"));
    emitUiDataChanged();
}

void ApplicationController::assignServerToInstanceFromUi(const QString& profileId, const QString& serverId, const QString& instanceId) {
    const QUuid profileUuid(profileId);
    const QUuid serverUuid(serverId);
    const QUuid instanceUuid(instanceId);
    const auto servers = profileRepository_->servers(profileUuid);
    const auto server = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& item) { return item.id == serverUuid; });
    auto instance = findManagedInstance(instanceUuid);
    if (server == servers.cend() || !instance.has_value()) {
        emit operationCompleted(false, QStringLiteral("Server or Instance not found"));
        return;
    }
    if (profileUuid.isNull() || serverUuid.isNull() || !server->enabled) {
        emit operationCompleted(false, QStringLiteral("Select an enabled Server from a valid Profile"));
        return;
    }
    const auto resolution = resolveChainServers(servers, *server);
    if (!resolution.ok()) {
        emit operationCompleted(false, QStringLiteral("Selected Server/Chain is not usable: %1").arg(resolution.error));
        return;
    }
    if (instance->profileId != profileUuid) {
        const auto profiles = profileRepository_->profiles();
        const auto profile = std::find_if(profiles.cbegin(), profiles.cend(),
            [&](const Profile& item) { return item.id == profileUuid; });
        if (profile != profiles.cend())
            applyProfileNetworkDefaults(*instance, *profile);
    }
    instance->profileId = profileUuid;
    // The Chain record owns its current ordered Hop IDs. Persist only the
    // selected Chain/Server identity so edits to a Chain propagate to Instances.
    instance->serverId = serverUuid;
    instance->chainServerIds.clear();
    if (saveManagedInstance(*instance)) {
        emit operationCompleted(true, QStringLiteral("Server assigned to Instance"));
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, QStringLiteral("Unable to assign server"));
    }
}

bool ApplicationController::selectServerForInstanceFromUi(const QString& instanceId, const QString& serverId) {
    const QUuid instanceUuid(instanceId);
    auto instance = findManagedInstance(instanceUuid);
    if (!instance.has_value()) {
        emit operationCompleted(false, QStringLiteral("Select an Instance first"));
        return false;
    }
    const QUuid selectedServerId(serverId);
    if (selectedServerId.isNull()) {
        emit operationCompleted(false, QStringLiteral("Invalid Server identifier"));
        return false;
    }
    const auto profiles = profileRepository_->profiles();
    for (const auto& profile : profiles) {
        const auto servers = profileRepository_->servers(profile.id);
        const auto server = std::find_if(servers.cbegin(), servers.cend(),
            [&](const Server& item) { return item.id == selectedServerId; });
        if (server == servers.cend()) continue;
        if (!server->enabled) {
            emit operationCompleted(false, QStringLiteral("The selected Server is disabled"));
            return false;
        }
        const auto resolution = resolveChainServers(servers, *server);
        if (!resolution.ok()) {
            emit operationCompleted(false, QStringLiteral("Selected Server/Chain is not usable: %1").arg(resolution.error));
            return false;
        }
        if (!instance->profileId.isNull() && instance->profileId != profile.id) {
            emit operationCompleted(false, QStringLiteral("This server belongs to another Profile than the Instance"));
            return false;
        }
        if (instance->profileId != profile.id)
            applyProfileNetworkDefaults(*instance, profile);
        instance->profileId = profile.id;
        // Persist the stable selected Server/Chain identity; never duplicate its hops.
        instance->serverId = server->id;
        instance->chainServerIds.clear();
        if (saveManagedInstance(*instance)) {
            if (instanceUuid.toString(QUuid::WithoutBraces) == focusedInstanceId_) {
                activeProfileId_ = profile.id.toString(QUuid::WithoutBraces);
                settings_->setValue("activeProfileId", activeProfileId_);
                settings_->sync();
            }
            emit operationCompleted(true, QStringLiteral("Server selected for Instance"));
            emitUiDataChanged();
            return true;
        }
        emit operationCompleted(false, QStringLiteral("Unable to select server"));
        return false;
    }
    emit operationCompleted(false, QStringLiteral("Server not found"));
    return false;
}

void ApplicationController::copyServerToClipboardFromUi(const QString& profileId, const QString& serverId) {
    const auto servers = profileRepository_->servers(QUuid(profileId));
    const auto server = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& item) { return item.id == QUuid(serverId); });
    if (server == servers.cend()) {
        emit operationCompleted(false, QStringLiteral("Server not found"));
        return;
    }
    QJsonObject data;
    data["name"] = server->name;
    data["protocol"] = server->protocol;
    data["address"] = server->address;
    data["port"] = static_cast<int>(server->port);
    data["settings"] = QJsonDocument::fromJson(server->settingsJson.toUtf8()).object();
    QGuiApplication::clipboard()->setText(QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Indented)));
    emit operationCompleted(true, QStringLiteral("Server details copied as JSON"));
}

QVariantMap ApplicationController::getServerDetailsFromUi(const QString& profileId, const QString& serverId) const {
    return getServerDetails(profileId, serverId);
}

QVariantList ApplicationController::getProfileServersFromUi(const QString& profileId) const {
    return getProfileServers(profileId);
}

QVariantList ApplicationController::getProfileServersForChain(const QString& profileId) const {
    return getProfileServersFromUi(profileId);
}

void ApplicationController::testServerFromUi(const QString& profileId, const QVariantMap& config, const QJSValue& callback) {
    QVariantMap form = config.value(QStringLiteral("config")).toMap();
    QString host = form.value(QStringLiteral("address")).toString().trimmed();
    quint16 port = static_cast<quint16>(form.value(QStringLiteral("port")).toUInt());

    if (config.value(QStringLiteral("type")).toString() == QStringLiteral("chain")) {
        const QVariantList hops = config.value(QStringLiteral("chain")).toList();
        if (!hops.isEmpty()) {
            const QString firstHopId = hops.first().toString();
            const auto servers = profileRepository_->servers(QUuid(profileId));
            const auto hop = std::find_if(servers.cbegin(), servers.cend(),
                [&](const Server& server) { return server.id == QUuid(firstHopId); });
            if (hop != servers.cend()) {
                host = hop->address;
                port = hop->port;
            }
        }
    }

    if (host.isEmpty() || port == 0) {
        if (callback.isCallable()) {
            QJSValueList args{QJSValue(false), QJSValue(QStringLiteral("A valid host and port are required"))};
            callback.call(args);
        }
        return;
    }

    auto* probe = new LatencyProbe(this);
    connect(probe, &LatencyProbe::finished, this,
        [probe, callback](bool success, qint64 elapsedMs, const QString& error) mutable {
            if (callback.isCallable()) {
                const QString message = success
                    ? QStringLiteral("TCP connection succeeded in %1 ms").arg(elapsedMs)
                    : error;
                QJSValueList args{QJSValue(success), QJSValue(message)};
                callback.call(args);
            }
            probe->deleteLater();
        });
    probe->start(host, port, 5000);
}

void ApplicationController::testAllServerLatenciesFromUi(const QString& profileId) {
    testAllServerLatencies(profileId);
}

void ApplicationController::testAllServerTunnelsFromUi(const QString& profileId) {
    testAllServerTunnels(profileId);
}

// ========================================================================
// Subscription management
// ========================================================================

void ApplicationController::addSubscriptionFromUi(const QString& profileId) {
    addSubscription(profileId);
}

void ApplicationController::addSubscriptionFromUi(const QString& profileId, const QString& name,
                                                   const QString& url, int intervalMinutes) {
    const QUuid profileUuid(profileId);
    const QUrl parsedUrl(url.trimmed());
    if (profileUuid.isNull() || !parsedUrl.isValid()
        || (parsedUrl.scheme() != QStringLiteral("http") && parsedUrl.scheme() != QStringLiteral("https"))
        || parsedUrl.host().isEmpty() || name.trimmed().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Enter a name and a valid HTTP(S) subscription URL"));
        return;
    }
    Subscription subscription;
    subscription.profileId = profileUuid;
    subscription.name = name.trimmed();
    subscription.url = parsedUrl.toString();
    subscription.enabled = true;
    subscription.updateIntervalMinutes = std::clamp(intervalMinutes, 15, 10080);
    if (!profileRepository_->saveSubscription(subscription)) {
        emit operationCompleted(false, QStringLiteral("Unable to save subscription"));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Subscription saved; fetching servers"));
    emitUiDataChanged();
    refreshSubscription(profileId, subscription.id.toString(QUuid::WithoutBraces));
}

void ApplicationController::updateSubscriptionFromUi(const QString& profileId, const QString& subscriptionId,
                                                      const QString& name, const QString& url, int intervalMinutes) {
    const QUuid profileUuid(profileId);
    const QUuid subscriptionUuid(subscriptionId);
    const QUrl parsedUrl(url.trimmed());
    if (profileUuid.isNull() || subscriptionUuid.isNull() || name.trimmed().isEmpty()
        || !parsedUrl.isValid()
        || (parsedUrl.scheme() != QStringLiteral("http") && parsedUrl.scheme() != QStringLiteral("https"))
        || parsedUrl.host().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Enter a name and a valid HTTP(S) subscription URL"));
        return;
    }
    auto subscriptions = profileRepository_->subscriptions(profileUuid);
    auto found = std::find_if(subscriptions.begin(), subscriptions.end(),
        [&](const Subscription& item) { return item.id == subscriptionUuid; });
    if (found == subscriptions.end()) {
        emit operationCompleted(false, QStringLiteral("Subscription not found"));
        return;
    }
    found->name = name.trimmed();
    found->url = parsedUrl.toString();
    found->updateIntervalMinutes = std::clamp(intervalMinutes, 15, 10080);
    if (!profileRepository_->saveSubscription(*found)) {
        emit operationCompleted(false, QStringLiteral("Unable to update subscription"));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Subscription updated"));
    emitUiDataChanged();
    refreshSubscription(profileId, subscriptionId);
}

void ApplicationController::editSubscriptionFromUi(const QString& profileId, const QString& subscriptionId) {
    Q_UNUSED(profileId);
    Q_UNUSED(subscriptionId);
}

void ApplicationController::removeSubscriptionFromUi(const QString& profileId, const QString& subscriptionId) {
    removeSubscription(profileId, subscriptionId);
}

void ApplicationController::refreshSubscriptionFromUi(const QString& profileId, const QString& subscriptionId) {
    refreshSubscription(profileId, subscriptionId);
}

void ApplicationController::refreshAllSubscriptionsFromUi(const QString& profileId) {
    refreshAllSubscriptions(profileId);
}

void ApplicationController::refreshProfileSubscriptionsFromUi(const QString& profileId) {
    refreshAllSubscriptions(profileId);
}

void ApplicationController::toggleSubscriptionEnabledFromUi(const QString& profileId, const QString& subscriptionId, bool enabled) {
    toggleSubscriptionEnabled(profileId, subscriptionId, enabled);
}

QVariantList ApplicationController::getProfileSubscriptionsFromUi(const QString& profileId) const {
    return getProfileSubscriptions(profileId);
}

// ========================================================================
// Chain builder
// ========================================================================

void ApplicationController::buildChainFromUi(const QString& profileId) {
    buildChain(profileId);
}

bool ApplicationController::saveChainFromUi(const QString& profileId, const QString& chainName,
                                             const QVariantList& hops, const QString& editingChainId) {
    const QUuid profileUuid(profileId);
    if (profileUuid.isNull()) {
        emit operationCompleted(false, QStringLiteral("Select a valid Profile before saving a Chain"));
        return false;
    }
    const auto profiles = profileRepository_->profiles();
    const auto profile = std::find_if(profiles.cbegin(), profiles.cend(),
        [&](const Profile& item) { return item.id == profileUuid; });
    if (profile == profiles.cend()) {
        emit operationCompleted(false, QStringLiteral("The selected Profile no longer exists"));
        return false;
    }

    const QString normalizedName = chainName.trimmed();
    if (normalizedName.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("A Chain name is required"));
        return false;
    }
    if (hops.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("A Proxy Chain must contain at least one Hop"));
        return false;
    }

    const auto profileServers = profileRepository_->servers(profileUuid);
    QList<QUuid> hopIds;
    QSet<QUuid> seen;
    for (const QVariant& value : hops) {
        const QUuid hopId(value.toString());
        if (hopId.isNull() || seen.contains(hopId)) {
            emit operationCompleted(false, QStringLiteral("The Chain contains an invalid or duplicate Hop"));
            return false;
        }
        const auto hop = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& item) { return item.id == hopId; });
        if (hop == profileServers.cend()) {
            emit operationCompleted(false, QStringLiteral("A selected Hop no longer exists in this Profile"));
            return false;
        }
        if (!hop->enabled || hop->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0
            || hop->address.trimmed().isEmpty() || hop->port == 0) {
            emit operationCompleted(false, QStringLiteral("A selected Hop is disabled, invalid, or is itself a Chain"));
            return false;
        }
        seen.insert(hopId);
        hopIds.append(hopId);
    }

    Server chain;
    if (!editingChainId.trimmed().isEmpty()) {
        const QUuid chainId(editingChainId);
        const auto existing = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& item) { return item.id == chainId; });
        if (existing == profileServers.cend()
            || existing->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0) {
            emit operationCompleted(false, QStringLiteral("The Chain being edited no longer exists"));
            return false;
        }
        chain = *existing;
    } else {
        chain.id = QUuid::createUuid();
        chain.profileId = profileUuid;
        chain.enabled = true;
        chain.pinned = false;
        chain.sortOrder = profileServers.size();
    }

    QJsonObject settings;
    const QJsonDocument previousSettings = QJsonDocument::fromJson(chain.settingsJson.toUtf8());
    if (previousSettings.isObject())
        settings = previousSettings.object();
    QJsonArray orderedHops;
    for (const QUuid& id : hopIds)
        orderedHops.append(id.toString(QUuid::WithoutBraces));
    settings.insert(QStringLiteral("serverIds"), orderedHops);
    settings.insert(QStringLiteral("chainMode"), hopIds.size() > 1 ? QStringLiteral("multi") : QStringLiteral("single"));

    chain.name = normalizedName;
    chain.protocol = QStringLiteral("chain");
    // The servers table requires an address and port; a Chain is resolved from its hops only.
    chain.address = QStringLiteral("chain");
    chain.port = 1;
    chain.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));

    if (!profileRepository_->saveServer(chain)) {
        emit operationCompleted(false, QStringLiteral("Unable to save Proxy Chain: %1").arg(profileRepository_->lastError()));
        return false;
    }

    emit operationCompleted(true, editingChainId.isEmpty()
        ? QStringLiteral("Proxy Chain created") : QStringLiteral("Proxy Chain updated"));
    emitUiDataChanged();
    return true;
}

// ========================================================================
// Config editor
// ========================================================================

void ApplicationController::editRawConfigFromUi(const QString& instanceId) {
    const auto selected = findManagedInstance(QUuid(instanceId));
    if (selected && selected->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor uses its dedicated managed settings and does not accept Xray/sing-box raw JSON."));
        return;
    }

    openConfigEditorFromUi(instanceId, "raw");
}

void ApplicationController::editDnsRoutingFromUi(const QString& instanceId) {
    editDnsRouting(QUuid(instanceId));
}

void ApplicationController::setConfigEditorTextFromUi(const QString& text) {
    if (configEditorText_ == text) return;
    configEditorText_ = text;
    
    // Update outline
    QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (doc.isObject()) {
        QJsonObject obj = doc.object();
        configEditorOutline_["inboundsCount"] = obj["inbounds"].isArray() ? obj["inbounds"].toArray().size() : 0;
        configEditorOutline_["outboundsCount"] = obj["outbounds"].isArray() ? obj["outbounds"].toArray().size() : 0;
    }
    
    emitUiDataChanged();
}

QString ApplicationController::getConfigEditorTextFromUi() const {
    return configEditorText_;
}

void ApplicationController::importConfigEditorFromUi(const QUrl& fileUrl) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    if (path.isEmpty()) { emit operationCompleted(false, QStringLiteral("Choose a local JSON file")); return; }
    const auto instance = findManagedInstance(QUuid(configEditorInstanceId_));
    if (!instance.has_value() || instance->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Select an Xray or sing-box Instance before importing JSON."));
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Unable to import configuration: %1").arg(file.errorString())); return;
    }
    const QByteArray bytes = file.readAll(); file.close();
    const ConfigValidationResult validation = instance->coreType == CoreType::Xray
        ? XrayAdapter().validateConfig(bytes) : SingBoxAdapter().validateConfig(bytes);
    if (!validation.valid) {
        emit operationCompleted(false, QStringLiteral("The selected Core rejected this JSON: %1").arg(validation.error)); return;
    }
    // Preserve original JSON text verbatim so unknown future fields survive round-trips.
    configEditorText_ = QString::fromUtf8(bytes);
    validateConfigEditorFromUi();
    emit operationCompleted(true, QStringLiteral("Configuration loaded into the editor. Save Override to apply it."));
}

void ApplicationController::exportConfigEditorFromUi(const QUrl& fileUrl) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    if (path.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Choose a local JSON file"));
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Unable to export configuration: %1").arg(file.errorString()));
        return;
    }
    const QByteArray data = configEditorText_.toUtf8();
    if (file.write(data) != data.size() || !file.commit()) {
        emit operationCompleted(false, QStringLiteral("Unable to finish configuration export: %1").arg(file.errorString()));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Configuration exported"));
}

void ApplicationController::copyConfigEditorToClipboardFromUi() {
    QGuiApplication::clipboard()->setText(configEditorText_);
    emit operationCompleted(true, QStringLiteral("Configuration copied to clipboard"));
}

void ApplicationController::saveConfigEditorFromUi(bool restart) {
    if (configEditorInstanceId_.isEmpty()) {
        emit operationCompleted(false, "No instance selected");
        return;
    }
    
    auto instanceOpt = findManagedInstance(QUuid(configEditorInstanceId_));
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, "Instance not found");
        return;
    }
    auto instance = instanceOpt.value();
    if (instance.coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor configuration is managed through Tor settings."));
        return;
    }
    
    const QByteArray configBytes = configEditorText_.toUtf8();
    const ConfigValidationResult validation = instance.coreType == CoreType::Xray
        ? XrayAdapter().validateConfig(configBytes) : SingBoxAdapter().validateConfig(configBytes);
    if (!validation.valid) {
        emit operationCompleted(false, QStringLiteral("The selected Core rejected this configuration: %1").arg(validation.error));
        return;
    }
    instance.rawConfig = configEditorText_;
    
    if (saveManagedInstance(instance)) {
        emit operationCompleted(true, "Configuration saved");
        if (restart) {
            restartInstance(QUuid(configEditorInstanceId_));
        }
    } else {
        emit operationCompleted(false, "Failed to save configuration");
    }
}

void ApplicationController::discardConfigOverrideFromUi() {
    if (configEditorInstanceId_.isEmpty()) return;
    
    auto instanceOpt = findManagedInstance(QUuid(configEditorInstanceId_));
    if (!instanceOpt.has_value()) return;
    auto instance = instanceOpt.value();
    
    instance.rawConfig.clear();
    if (saveManagedInstance(instance)) {
        configEditorText_ = instance.rawConfig;
        emit operationCompleted(true, "Override discarded");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to discard override");
    }
}

void ApplicationController::validateConfigEditorFromUi() {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(configEditorText_.toUtf8(), &parseError);
    configEditorValid_ = parseError.error == QJsonParseError::NoError && document.isObject();
    configEditorStatus_ = configEditorValid_
        ? tr("Valid JSON object")
        : tr("%1 at byte %2").arg(parseError.errorString()).arg(parseError.offset);

    const auto instanceOpt = findManagedInstance(QUuid(configEditorInstanceId_));
    if (!instanceOpt.has_value()) {
        configEditorCoreValid_ = false;
        configEditorCoreStatus_ = tr("Select an existing instance");
        configEditorPortsFree_ = false;
        configEditorPortsStatus_ = tr("No instance selected");
        configEditorChainValid_ = false;
        configEditorChainStatus_ = tr("No instance selected");
    } else {
        const Instance& instance = instanceOpt.value();
        const int coreType = instance.coreType == CoreType::Xray ? 0 : 1;
        configEditorCoreValid_ = isCoreInstalled(coreType);
        configEditorCoreStatus_ = configEditorCoreValid_
            ? tr("Core executable found")
            : tr("Required core executable is missing");

        const Instance* runtime = instanceRegistry_->find(instance.id);
        if (runtime && runtime->state == InstanceState::Running) {
            configEditorPortsFree_ = true;
            configEditorPortsStatus_ = tr("Ports are owned by this running instance");
        } else {
            QTcpServer portProbe;
            const bool socksFree = instance.socksPort == 0
                || portProbe.listen(QHostAddress::LocalHost, instance.socksPort);
            portProbe.close();
            const bool httpFree = instance.httpPort == 0
                || portProbe.listen(QHostAddress::LocalHost, instance.httpPort);
            portProbe.close();
            configEditorPortsFree_ = socksFree && httpFree;
            configEditorPortsStatus_ = configEditorPortsFree_
                ? tr("SOCKS and HTTP ports are available")
                : tr("One or more proxy ports are already in use");
        }

        configEditorChainValid_ = true;
        const auto servers = profileRepository_->servers(instance.profileId);
        for (const QUuid& hopId : instance.chainServerIds) {
            const auto hop = std::find_if(servers.cbegin(), servers.cend(),
                [&](const Server& server) { return server.id == hopId; });
            if (hop == servers.cend() || !hop->enabled
                || hop->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
                configEditorChainValid_ = false;
                break;
            }
        }
        configEditorChainStatus_ = configEditorChainValid_
            ? tr("Chain dependencies are available")
            : tr("A chain hop is missing, disabled, or nested");
    }

    const QString text = configEditorText_;
    configEditorOutline_["log"] = text.indexOf(QStringLiteral("\"log\""));
    configEditorOutline_["dns"] = text.indexOf(QStringLiteral("\"dns\""));
    configEditorOutline_["inbounds"] = text.indexOf(QStringLiteral("\"inbounds\""));
    configEditorOutline_["outbounds"] = text.indexOf(QStringLiteral("\"outbounds\""));
    configEditorOutline_["routing"] = text.indexOf(QStringLiteral("\"routing\""));
    configEditorOutline_["metrics"] = text.indexOf(QStringLiteral("\"metrics\""));
    if (configEditorValid_) {
        const QJsonObject object = document.object();
        configEditorOutline_["inboundsCount"] = object.value("inbounds").isArray() ? object.value("inbounds").toArray().size() : 0;
        configEditorOutline_["outboundsCount"] = object.value("outbounds").isArray() ? object.value("outbounds").toArray().size() : 0;
    }
    emitUiDataChanged();
}

// ========================================================================
// Profile routing/DNS
// ========================================================================

QVariantMap ApplicationController::getProfileRoutingDns(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto profiles = profileRepository_->profiles();
    for (const auto& profile : profiles) {
        if (profile.id == profileUuid) {
            QVariantMap map;
            map["dnsJson"] = profile.dnsJson;
            map["routingRulesJson"] = profile.routingRulesJson;
            return map;
        }
    }
    return {};
}

void ApplicationController::saveProfileRoutingDns(const QString& profileId, const QVariantMap& config) {
    QUuid profileUuid(profileId);
    auto profiles = profileRepository_->profiles();
    Profile* foundProfile = nullptr;
    for (auto& profile : profiles) {
        if (profile.id == profileUuid) {
            foundProfile = &profile;
            break;
        }
    }
    if (!foundProfile) {
        emit operationCompleted(false, "Profile not found");
        return;
    }
    
    if (config.contains("dnsJson")) foundProfile->dnsJson = config["dnsJson"].toString();
    if (config.contains("routingRulesJson")) foundProfile->routingRulesJson = config["routingRulesJson"].toString();
    
    if (profileRepository_->saveProfile(*foundProfile)) {
        emit operationCompleted(true, "Routing/DNS saved");
    } else {
        emit operationCompleted(false, "Failed to save routing/DNS");
    }
}

// ========================================================================
// Backup/Restore
// ========================================================================

void ApplicationController::backupDataFromUi() {
    backupData();
}

void ApplicationController::restoreDataFromUi() {
    restoreData();
}

// ========================================================================
// Core management
// ========================================================================

void ApplicationController::installCoreFromUi(int coreType) {
    installCore(coreType);
}

QVariantMap ApplicationController::getCoreStatusFromUi() const {
    return getCoreStatus();
}

bool ApplicationController::saveTorCoreSettingsFromUi(int socksPort, int httpPort, bool autoStart, const QString& optionsJson) {
    return saveTorServiceSettingsFromUi(socksPort, httpPort, autoStart, optionsJson);
}

bool ApplicationController::saveTorRuntimeOptionsFromUi(const QString& optionsJson) {
    auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(optionsJson.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit operationCompleted(false, QStringLiteral("Tor options must be a valid JSON object."));
        return false;
    }
    if (!service) {
        settings_->setValue(QStringLiteral("cores/torRuntimeOptions"), optionsJson);
        settings_->sync();
        emit operationCompleted(true, QStringLiteral("Tor runtime options saved. Create the Tor service from the Tor page to use them."));
        emitUiDataChanged();
        return true;
    }
    service->optionsJson = optionsJson;
    if (!torServiceRepository_->save(*service)) {
        emit operationCompleted(false, QStringLiteral("Unable to save Tor runtime options: %1").arg(torServiceRepository_->lastError()));
        return false;
    }
    emit operationCompleted(true, QStringLiteral("Tor runtime options saved."));
    emitUiDataChanged();
    return true;
}

void ApplicationController::setTorTransportPathFromUi(const QString& transport, const QUrl& fileUrl) {
    static const QSet<QString> supported = {
        QStringLiteral("lyrebird"), QStringLiteral("obfs4"), QStringLiteral("snowflake"),
        QStringLiteral("webtunnel"), QStringLiteral("meek_lite"),
        QStringLiteral("conjure"), QStringLiteral("dnstt")
    };
    if (!supported.contains(transport)) {
        emit operationCompleted(false, QStringLiteral("Unsupported Tor transport."));
        return;
    }
    const QString settingKey = (transport == QStringLiteral("obfs4") || transport == QStringLiteral("snowflake")
        || transport == QStringLiteral("webtunnel") || transport == QStringLiteral("meek_lite"))
        ? QStringLiteral("lyrebird") : transport;
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    const QFileInfo executable(path);
    if (!executable.exists() || !executable.isFile()) {
        emit operationCompleted(false, QStringLiteral("Selected transport executable does not exist."));
        return;
    }
#ifndef Q_OS_WIN
    if (!executable.isExecutable()) {
        emit operationCompleted(false, QStringLiteral("Selected transport file is not executable."));
        return;
    }
#else
    if (executable.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive) != 0) {
        emit operationCompleted(false, QStringLiteral("Choose a Windows .exe transport executable."));
        return;
    }
#endif
    settings_->setValue(QStringLiteral("cores/torTransportPaths/") + settingKey, executable.absoluteFilePath());
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("%1 path saved.").arg(settingKey));
    emitUiDataChanged();
}

void ApplicationController::saveTorTransportSelectionFromUi(const QStringList& transports) {
    static const QSet<QString> supported = {
        QStringLiteral("obfs4"), QStringLiteral("snowflake"), QStringLiteral("webtunnel"),
        QStringLiteral("meek_lite"), QStringLiteral("conjure"), QStringLiteral("dnstt")
    };
    QStringList selected;
    for (const QString& name : transports) {
        if (supported.contains(name) && !selected.contains(name)) selected.append(name);
    }
    settings_->setValue(QStringLiteral("cores/torEnabledTransports"), selected);
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Selected Tor transports saved."));
    emitUiDataChanged();
}

void ApplicationController::importTorBundleFromUi(const QUrl& folderUrl) {
    const QString selectedPath = folderUrl.isLocalFile() ? folderUrl.toLocalFile() : folderUrl.toString();
    const QFileInfo selectedInfo(selectedPath);
    if (!selectedInfo.exists() || !selectedInfo.isDir()) {
        emit operationCompleted(false, QStringLiteral("Select the Tor bundle folder, not an executable file."));
        return;
    }
    if (torServiceRepository_) {
        const auto service = torServiceRepository_->load();
        if (service) {
            const CoreProcess* running = coreProcessManager_ ? coreProcessManager_->find(service->id) : nullptr;
            if (running && running->isRunning()) {
                emit operationCompleted(false, QStringLiteral("Stop the Tor service before importing or replacing its bundle."));
                return;
            }
        }
    }

    QDir source(selectedInfo.absoluteFilePath());
#ifdef Q_OS_WIN
    const QString executableName = QStringLiteral("tor.exe");
#else
    const QString executableName = QStringLiteral("tor");
#endif
    // Accept either the directory containing tor itself or a parent directory
    // whose immediate "tor" child is the actual Expert Bundle root.
    if (!QFileInfo(source.filePath(executableName)).isFile() &&
        QFileInfo(source.filePath(QStringLiteral("tor"))).isDir()) {
        source.cd(QStringLiteral("tor"));
    }
    const QString sourceExecutable = source.filePath(executableName);
    const QFileInfo sourceBinary(sourceExecutable);
    if (!sourceBinary.isFile()) {
        emit operationCompleted(false, QStringLiteral("The selected folder does not contain %1. Select the Tor Expert Bundle directory.").arg(executableName));
        return;
    }
#ifndef Q_OS_WIN
    if (!sourceBinary.isExecutable()) {
        emit operationCompleted(false, QStringLiteral("The Tor executable is not marked executable. Fix its permissions and import again."));
        return;
    }
#endif

    const QString coresRoot = QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores"));
    if (!QDir().mkpath(coresRoot)) {
        emit operationCompleted(false, QStringLiteral("Unable to create CoreDeck's private cores directory."));
        return;
    }
    const QString sourceCanonical = QFileInfo(source.absolutePath()).canonicalFilePath();
    const QString coresCanonical = QFileInfo(coresRoot).canonicalFilePath();
    if (!sourceCanonical.isEmpty() && !coresCanonical.isEmpty() &&
        (sourceCanonical == coresCanonical ||
         sourceCanonical.startsWith(coresCanonical + QDir::separator()) ||
         coresCanonical.startsWith(sourceCanonical + QDir::separator()))) {
        emit operationCompleted(false, QStringLiteral("Choose the original Tor bundle outside CoreDeck's private data and cores directories."));
        return;
    }
    const QString stagingPath = QDir(coresRoot).filePath(QStringLiteral("tor-import-staging"));
    const QString destinationPath = QDir(coresRoot).filePath(QStringLiteral("tor"));
    QDir staging(stagingPath);
    if (staging.exists() && !staging.removeRecursively()) {
        emit operationCompleted(false, QStringLiteral("Unable to clear the previous incomplete Tor import."));
        return;
    }
    if (!QDir().mkpath(stagingPath)) {
        emit operationCompleted(false, QStringLiteral("Unable to create a staging directory for the Tor bundle."));
        return;
    }

    QString copyError;
    QDirIterator it(source.absolutePath(), QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString sourceEntry = it.next();
        const QFileInfo entryInfo(sourceEntry);
        const QString relative = source.relativeFilePath(sourceEntry);
        const QString targetEntry = QDir(stagingPath).filePath(relative);
        if (entryInfo.isDir()) {
            if (!QDir().mkpath(targetEntry)) { copyError = QStringLiteral("Cannot create directory: %1").arg(relative); break; }
            continue;
        }
        if (!QDir().mkpath(QFileInfo(targetEntry).absolutePath())) {
            copyError = QStringLiteral("Cannot create parent directory for: %1").arg(relative); break;
        }
        if (QFileInfo::exists(targetEntry) || !QFile::copy(sourceEntry, targetEntry)) {
            copyError = QStringLiteral("Cannot copy bundle file: %1").arg(relative); break;
        }
        QFile::setPermissions(targetEntry, entryInfo.permissions());
    }
    if (!copyError.isEmpty()) {
        QDir(stagingPath).removeRecursively();
        emit operationCompleted(false, QStringLiteral("Tor bundle import failed: %1").arg(copyError));
        return;
    }

    const QString stagedExecutable = QDir(stagingPath).filePath(executableName);
    if (!QFileInfo(stagedExecutable).isFile()) {
        QDir(stagingPath).removeRecursively();
        emit operationCompleted(false, QStringLiteral("The imported bundle is missing its Tor executable."));
        return;
    }
#ifndef Q_OS_WIN
    QFile::setPermissions(stagedExecutable, QFileInfo(stagedExecutable).permissions()
        | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
#endif
    QProcess versionProbe;
    versionProbe.setProgram(stagedExecutable);
    versionProbe.setArguments({QStringLiteral("--version")});
    versionProbe.setWorkingDirectory(stagingPath);
    QProcessEnvironment probeEnvironment = QProcessEnvironment::systemEnvironment();
#ifndef Q_OS_WIN
    QStringList loaderPaths{stagingPath};
    const QString oldLoaderPath = probeEnvironment.value(QStringLiteral("LD_LIBRARY_PATH"));
    if (!oldLoaderPath.isEmpty()) loaderPaths.append(oldLoaderPath.split(QLatin1Char(':'), Qt::SkipEmptyParts));
    probeEnvironment.insert(QStringLiteral("LD_LIBRARY_PATH"), loaderPaths.join(QLatin1Char(':')));
#endif
    versionProbe.setProcessEnvironment(probeEnvironment);
    versionProbe.start();
    const bool probeStarted = versionProbe.waitForStarted(3000);
    const bool probeFinished = probeStarted && versionProbe.waitForFinished(7000);
    if (!probeFinished && versionProbe.state() != QProcess::NotRunning) {
        versionProbe.kill();
        versionProbe.waitForFinished(1500);
    }
    if (!probeStarted || !probeFinished ||
        versionProbe.exitStatus() != QProcess::NormalExit || versionProbe.exitCode() != 0) {
        const QString diagnostic = QString::fromUtf8(versionProbe.readAllStandardError()).trimmed();
        QDir(stagingPath).removeRecursively();
        emit operationCompleted(false, QStringLiteral("Tor bundle validation failed. The executable could not run with its bundled libraries: %1")
            .arg(diagnostic.isEmpty() ? versionProbe.errorString() : diagnostic));
        return;
    }
    const QString versionOutput = QString::fromUtf8(versionProbe.readAllStandardOutput()).trimmed();
    if (!versionOutput.contains(QStringLiteral("Tor version"), Qt::CaseInsensitive)) {
        QDir(stagingPath).removeRecursively();
        emit operationCompleted(false, QStringLiteral("The selected executable did not identify itself as Tor."));
        return;
    }

    auto probeTransportVersion = [&](const QString& executable) {
        if (!QFileInfo(executable).isFile()) return QString();
        QProcess probe;
        probe.setProgram(executable);
        probe.setArguments({QStringLiteral("--version")});
        probe.setWorkingDirectory(stagingPath);
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
#ifndef Q_OS_WIN
        QStringList loaderPaths{stagingPath};
        const QString oldLoaderPath = environment.value(QStringLiteral("LD_LIBRARY_PATH"));
        if (!oldLoaderPath.isEmpty()) loaderPaths.append(oldLoaderPath.split(QLatin1Char(':'), Qt::SkipEmptyParts));
        environment.insert(QStringLiteral("LD_LIBRARY_PATH"), loaderPaths.join(QLatin1Char(':')));
#endif
        probe.setProcessEnvironment(environment);
        probe.start();
        if (!probe.waitForStarted(1500)) return QString();
        if (!probe.waitForFinished(2000)) {
            probe.kill();
            probe.waitForFinished(500);
            return QString();
        }
        QString output = QString::fromUtf8(probe.readAllStandardOutput()).trimmed();
        if (output.isEmpty()) output = QString::fromUtf8(probe.readAllStandardError()).trimmed();
        return output.section(QLatin1Char('\n'), 0, 0).trimmed();
    };
#ifdef Q_OS_WIN
    const QString transportSuffix = QStringLiteral(".exe");
#else
    const QString transportSuffix;
#endif
    const QString stagedTransportDir = QDir(stagingPath).filePath(QStringLiteral("pluggable_transports"));
    const QString lyrebirdVersion = probeTransportVersion(QDir(stagedTransportDir).filePath(QStringLiteral("lyrebird") + transportSuffix));
    const QString conjureVersion = probeTransportVersion(QDir(stagedTransportDir).filePath(QStringLiteral("conjure-client") + transportSuffix));
    const QString dnsttVersion = probeTransportVersion(QDir(stagedTransportDir).filePath(QStringLiteral("dnstt-client") + transportSuffix));

    const QString backupPath = QDir(coresRoot).filePath(QStringLiteral("tor-import-previous"));
    if (QDir(backupPath).exists() && !QDir(backupPath).removeRecursively()) {
        QDir(stagingPath).removeRecursively();
        emit operationCompleted(false, QStringLiteral("Unable to clear the previous Tor bundle backup."));
        return;
    }
    const bool hadPrevious = QDir(destinationPath).exists();
    if (hadPrevious && !QDir(coresRoot).rename(QStringLiteral("tor"), QStringLiteral("tor-import-previous"))) {
        QDir(stagingPath).removeRecursively();
        emit operationCompleted(false, QStringLiteral("Unable to move the current Tor bundle aside safely."));
        return;
    }
    if (!QDir(coresRoot).rename(QStringLiteral("tor-import-staging"), QStringLiteral("tor"))) {
        if (hadPrevious) QDir(coresRoot).rename(QStringLiteral("tor-import-previous"), QStringLiteral("tor"));
        emit operationCompleted(false, QStringLiteral("Unable to activate the imported Tor bundle; the previous installation was restored."));
        return;
    }

    settings_->remove(QStringLiteral("cores/torPath"));
    settings_->remove(QStringLiteral("cores/torRuntimeOptions"));
    if (torServiceRepository_) {
        auto service = torServiceRepository_->load();
        if (service) {
            QJsonParseError savedOptionsError;
            QJsonDocument savedOptions = QJsonDocument::fromJson(service->optionsJson.toUtf8(), &savedOptionsError);
            QJsonObject cleanOptions = savedOptionsError.error == QJsonParseError::NoError && savedOptions.isObject()
                ? savedOptions.object() : QJsonObject{};
            cleanOptions.remove(QStringLiteral("torExecutable"));
            cleanOptions.remove(QStringLiteral("transportPlugins"));
            service->optionsJson = QString::fromUtf8(QJsonDocument(cleanOptions).toJson(QJsonDocument::Compact));
            if (!torServiceRepository_->save(*service)) {
                emit operationCompleted(false, QStringLiteral("Tor bundle imported, but legacy service settings could not be reset: %1")
                    .arg(torServiceRepository_->lastError()));
                return;
            }
        }
    }
    // A previous manual transport selection must never override the imported
    // bundle. Resolve all managed transports from the same private Tor tree.
    for (const QString& key : {
             QStringLiteral("lyrebird"), QStringLiteral("obfs4"), QStringLiteral("snowflake"),
             QStringLiteral("webtunnel"), QStringLiteral("meek_lite"),
             QStringLiteral("conjure"), QStringLiteral("dnstt")}) {
        settings_->remove(QStringLiteral("cores/torTransportPaths/") + key);
    }
    settings_->setValue(QStringLiteral("cores/torVersion"), versionOutput.section(QLatin1Char('\n'), 0, 0).trimmed());
    settings_->setValue(QStringLiteral("cores/torTransportVersions/lyrebird"), lyrebirdVersion);
    settings_->setValue(QStringLiteral("cores/torTransportVersions/conjure"), conjureVersion);
    settings_->setValue(QStringLiteral("cores/torTransportVersions/dnstt"), dnsttVersion);
    settings_->sync();
    if (torServiceRepository_) {
        auto service = torServiceRepository_->load();
        if (service) {
            QJsonParseError optionsError;
            QJsonDocument optionsDocument = QJsonDocument::fromJson(service->optionsJson.toUtf8(), &optionsError);
            QJsonObject options = optionsError.error == QJsonParseError::NoError && optionsDocument.isObject()
                ? optionsDocument.object() : QJsonObject{};
            options.remove(QStringLiteral("torExecutable"));
            service->optionsJson = QString::fromUtf8(QJsonDocument(options).toJson(QJsonDocument::Compact));
            torServiceRepository_->save(*service);
        }
    }
    emit operationCompleted(true, QStringLiteral("Tor %1 imported and validated. CoreDeck now uses its private bundle at %2.")
        .arg(versionOutput.section(QLatin1Char('\n'), 0, 0), destinationPath));
    emitUiDataChanged();
}

// ========================================================================
// Logs
// ========================================================================

// ========================================================================
// Settings
// ========================================================================

// ========================================================================
// Traffic/Statistics
// ========================================================================

// ========================================================================
// Utility
// ========================================================================

QString ApplicationController::getVersionFromUi() const {
    return getVersion();
}

void ApplicationController::openExternalUrlFromUi(const QString& url) {
    openExternalUrl(url);
}

QVariantMap ApplicationController::parseShareLink(const QString& link) const {
    // Use ShareLinkParser - need a profileId, use empty UUID for parsing only
    ::coredeck::ShareLinkParser parser;
    auto result = parser.parse(link, QUuid());
    QVariantMap map;
    map["valid"] = result.server.has_value();
    if (!result.server.has_value()) {
        map["error"] = result.error;
    } else {
        map["server"] = prepareServerMap(*result.server);
    }
    return map;
}

void ApplicationController::scanQRCodeFromUi(const QVariant& callback) {
    Q_UNUSED(callback);
    // TODO: Implement QR code scanning
    emit operationCompleted(false, "QR code scanning not implemented yet");
}

void ApplicationController::pickImageFromUi(const QVariant& callback) {
    Q_UNUSED(callback);
    // TODO: Implement image picking
    emit operationCompleted(false, "Image picking not implemented yet");
}

QVariantMap ApplicationController::generateOutboundJson(const QString& typeId, const QVariantMap& formData, const QVariantList& chainHops) const {
    Q_UNUSED(typeId);
    Q_UNUSED(formData);
    Q_UNUSED(chainHops);
    // TODO: Implement outbound JSON generation
    return {{"error", "Not implemented"}};
}

// ========================================================================
// Private helpers
// ========================================================================

void ApplicationController::updateFocusedInstanceProperties() {
    // This is called when the focused instance changes
    emitUiDataChanged();
}

QVariantMap ApplicationController::parseServerSettings(const QString& protocol, const QVariantMap& formData) const {
    Q_UNUSED(protocol);
    Q_UNUSED(formData);
    // TODO: Implement protocol-specific settings parsing
    return {};
}


} // namespace coredeck
