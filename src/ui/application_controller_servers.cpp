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
#include "core/wireguard_config_importer.h"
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


int ApplicationController::importWireGuardConfigFromUi(const QString& profileId,
                                                                      const QString& content,
                                                                      const QString& awgVersion,
                                                                      const QString& sourceName)
{
    const QUuid id(profileId);
    if (!profileRepository_) {
        emit operationCompleted(false, QStringLiteral("Profile repository is unavailable."));
        return -1;
    }
    const QList<Profile> profiles = profileRepository_->profiles();
    if (id.isNull() || std::none_of(profiles.cbegin(), profiles.cend(),
            [&](const Profile& profile) { return profile.id == id; })) {
        emit operationCompleted(false, QStringLiteral("Select an existing Profile before importing a WireGuard configuration."));
        return -1;
    }

    WireGuardConfigImportResult parsed = WireGuardConfigImporter::parse(content, sourceName, awgVersion);
    if (!parsed.ok()) {
        emit operationCompleted(false, QStringLiteral("WireGuard import failed: %1").arg(parsed.error));
        return -1;
    }

    const QList<Server> existing = profileRepository_->servers(id);
    QSet<QString> fingerprints;
    for (const Server& server : existing) {
        fingerprints.insert(server.protocol + QLatin1Char('|') + server.address + QLatin1Char('|') +
            QString::number(server.port) + QLatin1Char('|') + server.settingsJson);
    }

    QList<Server> toSave;
    for (Server& server : parsed.servers) {
        server.profileId = id;
        server.sortOrder = existing.size() + toSave.size();
        const QString fingerprint = server.protocol + QLatin1Char('|') + server.address + QLatin1Char('|') +
            QString::number(server.port) + QLatin1Char('|') + server.settingsJson;
        if (fingerprints.contains(fingerprint)) continue;
        fingerprints.insert(fingerprint);
        toSave.append(server);
    }
    if (toSave.isEmpty()) {
        emit operationCompleted(true, QStringLiteral("All WireGuard peers from this file already exist in the selected Profile."));
        return 0;
    }
    if (!profileRepository_->saveServersAtomically(toSave)) {
        emit operationCompleted(false, QStringLiteral("CoreDeck could not save the imported WireGuard peers. No partial import was kept."));
        return -1;
    }

    QString message = QStringLiteral("Imported %1 WireGuard peer(s) into the selected Profile.")
        .arg(toSave.size());
    if (!parsed.warnings.isEmpty())
        message += QStringLiteral(" Warnings: %1").arg(parsed.warnings.join(QStringLiteral(" ")));
    emit operationCompleted(true, message);
    emitUiDataChanged();
    return toSave.size();
}

QString ApplicationController::autoSelectBestServerForInstanceFromUi(const QString& instanceId)
{
    return autoSelectBestServerForInstance(instanceId, false);
}

QString ApplicationController::autoSelectBestWarpExitForInstanceFromUi(const QString& instanceId)
{
    return autoSelectBestServerForInstance(instanceId, true);
}

QString ApplicationController::autoSelectBestServerForInstance(const QString& instanceId, bool warpOnly)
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
    if (autoSelectionInProgress_.contains(id)) {
        emit operationCompleted(false, QStringLiteral("Automatic selection is already running for this Instance."));
        return {};
    }
    if (!autoSelectionInProgress_.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Another automatic server-selection job is already running. Wait for it to finish or cancel it first."));
        return {};
    }

    const QList<Server> profileServers = profileRepository_->servers(managed->profileId);
    if (profileServers.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("The selected Profile has no servers."));
        return {};
    }

    const bool useSingBoxLx = managed->coreType == CoreType::SingBox && settings_ &&
        settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool();
    SingBoxRuntimeInfo selectedSingBoxRuntime;
    if (useSingBoxLx) {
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
    const CoreCapability capabilities = managed->coreType == CoreType::SingBox
        ? CoreCapabilityRegistry::forSingBoxRuntime(useSingBoxLx && selectedSingBoxRuntime.valid && selectedSingBoxRuntime.singBoxLx)
        : CoreCapabilityRegistry::forCore(managed->coreType);

    const QString networkFingerprint = ConnectionIntelligence::networkFingerprint();
    QList<Server> orderedServers = profileServers;
    if (warpOnly) {
        const Instance warp = warpRuntimeAdapter();
        const Instance* warpRuntime = !warp.id.isNull() && instanceRegistry_ ? instanceRegistry_->find(warp.id) : nullptr;
        if (warp.id.isNull() || !warpRuntime || warpRuntime->state != InstanceState::Running) {
            emit operationCompleted(false, QStringLiteral("Start the WARP service before automatically selecting a WARP exit."));
            return {};
        }
        QList<QUuid> warpHopIds;
        for (const Server& server : profileServers) {
            if (server.protocol.compare(QStringLiteral("socks"), Qt::CaseInsensitive) != 0) continue;
            const QJsonObject settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
            if (settings.value(QStringLiteral("coreDeckInstanceId")).toString()
                == warp.id.toString(QUuid::WithoutBraces))
                warpHopIds.append(server.id);
        }
        if (warpHopIds.isEmpty()) {
            emit operationCompleted(false, QStringLiteral("Add the WARP SOCKS5 hop to this Profile first."));
            return {};
        }
        orderedServers.erase(std::remove_if(orderedServers.begin(), orderedServers.end(),
            [&warpHopIds](const Server& candidate) {
                if (candidate.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0) return true;
                const QJsonArray hops = QJsonDocument::fromJson(candidate.settingsJson.toUtf8())
                    .object().value(QStringLiteral("serverIds")).toArray();
                return hops.size() < 2 || !warpHopIds.contains(QUuid(hops.first().toString()));
            }), orderedServers.end());
        if (orderedServers.isEmpty()) {
            emit operationCompleted(false, QStringLiteral("Create at least one WARP-first Chain with an exit server in this Profile."));
            return {};
        }
    }
    const int maximumCandidates = qBound(1,
        QSettings().value(QStringLiteral("deck/autoSelectMaxCandidates"), 50).toInt(), 100);
    if (!networkFingerprint.isEmpty() && settings_) {
        const QString key = QStringLiteral("connection/lastKnownGood/%1/%2")
            .arg(networkFingerprint, managed->profileId.toString(QUuid::WithoutBraces));
        const QString lastKnownGoodId = settings_->value(key).toString();
        const auto knownGood = std::find_if(orderedServers.begin(), orderedServers.end(),
            [&](const Server& server) { return server.id.toString(QUuid::WithoutBraces) == lastKnownGoodId; });
        if (knownGood != orderedServers.end() && knownGood != orderedServers.begin())
            std::rotate(orderedServers.begin(), knownGood, knownGood + 1);
    }

    QList<Server> eligible;
    for (const Server& candidate : orderedServers) {
        if (!candidate.enabled) continue;
        const ChainServerResolution resolution = resolveChainServers(profileServers, candidate);
        if (!resolution.ok() || resolution.servers.isEmpty()) continue;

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

        bool dependenciesReady = true;
        for (const QUuid& dependencyId : dependencies.instanceIds) {
            const auto dependency = findManagedInstance(dependencyId);
            const Instance* dependencyState = instanceRegistry_->find(dependencyId);
            if (!dependency || !dependencyState || dependencyState->state != InstanceState::Running ||
                dependency->coreType == CoreType::External ||
                (dependency->coreType == CoreType::Tor && torBootstrapPercent_.value(dependencyId, 0) < 100)) {
                dependenciesReady = false;
                break;
            }
        }
        if (!dependenciesReady) continue;

        bool configValid = false;
        if (managed->coreType == CoreType::Xray) {
            configValid = XrayConfigBuilder().build(candidateInstance, resolution.servers).ok;
        } else {
            configValid = singBoxBuilder.build(candidateInstance, resolution.servers).ok;
        }
        if (!configValid) continue;
        eligible.append(candidate);
        if (eligible.size() >= maximumCandidates) break;
    }
    if (eligible.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("No enabled, compatible server has a valid configuration and ready dependencies."));
        return {};
    }

    struct AutoSelectionState {
        QUuid instanceId;
        QUuid profileId;
        CoreType coreType{CoreType::External};
        QList<Server> candidates;
        QSet<QUuid> tested;
        int nextIndex{0};
        int activeCount{0};
        int completedCount{0};
        int concurrency{2};
        bool stabilityPhase{false};
        bool speedPhase{false};
        bool useSingBoxLx{false};
        QString singBoxRuntimeVersion;
        QString singBoxBuildTags;
        QString networkFingerprint;
    };
    auto state = QSharedPointer<AutoSelectionState>::create();
    state->instanceId = id;
    state->profileId = managed->profileId;
    state->coreType = managed->coreType;
    state->candidates = eligible;
    state->concurrency = qBound(1, QSettings().value(QStringLiteral("deck/autoSelectConcurrency"), 2).toInt(), 3);
    state->useSingBoxLx = useSingBoxLx;
    state->singBoxRuntimeVersion = selectedSingBoxRuntime.version;
    state->singBoxBuildTags = selectedSingBoxRuntime.buildTags.join(QLatin1Char(','));
    state->networkFingerprint = networkFingerprint;

    autoSelectionCancelRequested_.remove(id);
    autoSelectionInProgress_.insert(id);
    auto next = QSharedPointer<std::function<void()>>::create();
    *next = [this, state, next]() {
        const QString instanceKey = state->instanceId.toString(QUuid::WithoutBraces);
        const auto finish = [this, state, next, instanceKey](bool success, const QString& message,
                                                            const QString& selectedId) {
            autoSelectionInProgress_.remove(state->instanceId);
            autoSelectionCancelRequested_.remove(state->instanceId);
            emit autoSelectionFinished(instanceKey, success, message, selectedId);
            QTimer::singleShot(0, this, [next] { *next = std::function<void()>{}; });
        };

        if (autoSelectionCancelRequested_.contains(state->instanceId)) {
            if (state->activeCount == 0)
                finish(false, QStringLiteral("Automatic selection was cancelled. The previous server selection was kept."), QString());
            return;
        }

        while (state->activeCount < state->concurrency &&
               state->nextIndex < state->candidates.size()) {
            const Server candidate = state->candidates.at(state->nextIndex++);
            emit autoSelectionProgress(instanceKey, state->nextIndex,
                static_cast<int>(state->candidates.size()), candidate.name);
            const QString probeMode = state->speedPhase ? QStringLiteral("speed") : QStringLiteral("real");
            const QString pendingMessage = state->speedPhase
                ? QStringLiteral("Auto Select speed probe pending.")
                : QStringLiteral("Auto Select tunnel probe pending.");
            if (!profileRepository_->saveServerTestResult(candidate.id, probeMode, false,
                    pendingMessage, -1.0)) {
                if (state->stabilityPhase) state->tested.remove(candidate.id);
                ++state->completedCount;
                continue;
            }

            ++state->activeCount;
            const QString profileId = state->profileId.toString(QUuid::WithoutBraces);
            const QString serverId = candidate.id.toString(QUuid::WithoutBraces);
            runServerProbe(profileId, serverId, state->speedPhase, [this, state, next, candidateId = candidate.id] {
                QTimer::singleShot(0, this, [this, state, next, candidateId] {
                    state->tested.insert(candidateId);
                    state->activeCount = qMax(0, state->activeCount - 1);
                    ++state->completedCount;
                    (*next)();
                });
            }, state->coreType);
        }

        if (state->activeCount != 0 || state->nextIndex < state->candidates.size())
            return;

        if (autoSelectionCancelRequested_.contains(state->instanceId)) {
            finish(false, QStringLiteral("Automatic selection was cancelled. The previous server selection was kept."), QString());
            return;
        }

        if (!state->networkFingerprint.isEmpty() &&
            ConnectionIntelligence::networkFingerprint() != state->networkFingerprint) {
            finish(false, QStringLiteral("The active network changed during probing; no result was applied. Run Auto Select again on the current network."), QString());
            return;
        }

        const auto current = findManagedInstance(state->instanceId);
        const Instance* currentState = instanceRegistry_->find(state->instanceId);
        if (!current || !currentState || current->profileId != state->profileId ||
            current->coreType != state->coreType || currentState->state == InstanceState::Running ||
            currentState->state == InstanceState::Starting || currentState->state == InstanceState::Stopping) {
            finish(false, QStringLiteral("Instance or Profile changed during testing; the selected server was not modified."), QString());
            return;
        }

        const bool currentUseSingBoxLx = current->coreType == CoreType::SingBox && settings_ &&
            settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool();
        if (currentUseSingBoxLx != state->useSingBoxLx) {
            finish(false, QStringLiteral("The selected sing-box runtime changed during testing; run Auto Select again."), QString());
            return;
        }
        if (state->useSingBoxLx) {
            const QString executable = SingBoxAdapter().findExecutable(QCoreApplication::applicationDirPath());
            const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
            if (!runtime.valid || !runtime.singBoxLx || runtime.version != state->singBoxRuntimeVersion ||
                runtime.buildTags.join(QLatin1Char(',')) != state->singBoxBuildTags) {
                finish(false, QStringLiteral("The sing-box-lx binary changed during testing; no server was selected."), QString());
                return;
            }
        }

        const QList<Server> currentServers = profileRepository_->servers(state->profileId);
        QList<Server> testedServers;
        QHash<QUuid, QList<ServerTestHistory>> testHistory;
        for (const Server& candidate : currentServers) {
            if (!state->tested.contains(candidate.id)) continue;
            testedServers.append(candidate);
            testHistory.insert(candidate.id, profileRepository_->serverTestHistory(candidate.id, 8));
        }
        const QVector<RankedServer> ranked = ConnectionIntelligence::rankServers(
            testedServers, QDateTime::currentDateTimeUtc(), 60, testHistory);
        if (ranked.isEmpty()) {
            finish(false, QStringLiteral("No candidate passed the end-to-end tunnel probe. The previous server selection was kept."), QString());
            return;
        }

        if (!state->stabilityPhase) {
            // Re-test the five strongest candidates. This produces a second
            // independent end-to-end sample and lets the scorer penalize
            // unstable links instead of selecting from a single lucky probe.
            state->candidates.clear();
            const int stabilityCandidates = qMin(5, static_cast<int>(ranked.size()));
            for (int i = 0; i < stabilityCandidates; ++i)
                state->candidates.append(ranked.at(i).server);
            state->nextIndex = 0;
            state->stabilityPhase = true;
            emit autoSelectionProgress(instanceKey, 0, static_cast<int>(state->candidates.size()),
                QStringLiteral("Stability verification"));
            QTimer::singleShot(0, this, [next] { (*next)(); });
            return;
        }

        if (!state->speedPhase) {
            // Measure throughput only for the three strongest candidates after
            // two successful tunnel rounds. This bounds bandwidth consumption
            // while allowing the final score to include fresh speed samples.
            state->speedPhase = true;
            state->candidates.clear();
            const int speedCandidates = qMin(3, static_cast<int>(ranked.size()));
            for (int i = 0; i < speedCandidates; ++i)
                state->candidates.append(ranked.at(i).server);
            state->nextIndex = 0;
            state->completedCount = 0;
            emit autoSelectionProgress(instanceKey, 0, static_cast<int>(state->candidates.size()),
                QStringLiteral("Throughput verification"));
            QTimer::singleShot(0, this, [next] { (*next)(); });
            return;
        }

        Instance updated = *current;
        updated.serverId = ranked.first().server.id;
        updated.chainServerIds.clear();
        if (!saveManagedInstance(updated)) {
            finish(false, QStringLiteral("The best tunnel was found, but CoreDeck could not save the selected server."), QString());
            return;
        }
        instanceRegistry_->update(updated);
        const QString selectedId = updated.serverId.toString(QUuid::WithoutBraces);
        if (!state->networkFingerprint.isEmpty() && settings_) {
            const QString key = QStringLiteral("connection/lastKnownGood/%1/%2")
                .arg(state->networkFingerprint, state->profileId.toString(QUuid::WithoutBraces));
            settings_->setValue(key, selectedId);
            settings_->sync();
        }
        const QString message = QStringLiteral("Selected %1 — %2 (score %3).")
            .arg(ranked.first().server.name, ranked.first().explanation)
            .arg(ranked.first().score, 0, 'f', 1);
        finish(true, message, selectedId);
        emitUiDataChanged();
    };
    (*next)();
    return {};
}

void ApplicationController::cancelAutoSelectBestServerForInstanceFromUi(const QString& instanceId)
{
    const QUuid id(instanceId);
    if (id.isNull() || !autoSelectionInProgress_.contains(id)) return;
    autoSelectionCancelRequested_.insert(id);
    emit operationCompleted(true, QStringLiteral("Cancellation requested. Active tunnel probes will finish before selection stops."));
}


} // namespace coredeck
