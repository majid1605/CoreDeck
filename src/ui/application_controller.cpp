#include "ui/application_controller.h"
#include <QtGlobal>
#include "domain/dns_policy.h"
#include "application/connection_intelligence.h"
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
#include "core/core_validation_runner.h"
#include "core/share_link_parser.h"
#include "core/singbox_adapter.h"
#include "core/singbox_runtime_info.h"
#include "core/singbox_config_builder.h"
#include "core/singbox_traffic_parser.h"
#include "core/subscription_payload_decoder.h"
#include "core/subscription_fetch_policy.h"
#include "core/xray_adapter.h"
#include "core/xray_config_builder.h"
#include "core/xray_config_importer.h"
#include "core/tor_config_builder.h"
#include "infrastructure/database_connection.h"
#include "infrastructure/database_backup_service.h"
#include "infrastructure/credential_key.h"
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
#include <openssl/crypto.h>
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
#include <QSqlError>
#include <QSqlQuery>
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
namespace {
QJsonObject remapImportedRoutingForCoreDeck(const QJsonObject& sourceRouting,
                                             const QJsonArray& sourceInbounds,
                                             const QJsonObject& sourceDns,
                                             const QList<ImportedOutbound>& sourceOutbounds,
                                             QStringList& warnings) {
    QMap<QString, QString> outboundTags;
    QSet<QString> mappedRemoteTags;
    for (const ImportedOutbound& outbound : sourceOutbounds) {
        if (outbound.selectable) {
            outboundTags.insert(outbound.originalTag, QStringLiteral("proxy"));
        } else if (outbound.protocol == QStringLiteral("freedom") ||
                   outbound.protocol == QStringLiteral("direct")) {
            outboundTags.insert(outbound.originalTag, QStringLiteral("direct"));
        } else if (outbound.protocol == QStringLiteral("blackhole") ||
                   outbound.protocol == QStringLiteral("block")) {
            outboundTags.insert(outbound.originalTag, QStringLiteral("block"));
        }
    }

    // DNS-generated traffic uses DNS-owned tags, not an Xray inbound
    // object. Preserve these tags because the imported DNS object is retained
    // verbatim at Profile scope and its routing rules must still match.
    QSet<QString> dnsTags;
    const QString dnsTag = sourceDns.value(QStringLiteral("tag")).toString().trimmed();
    if (!dnsTag.isEmpty()) dnsTags.insert(dnsTag);
    const QJsonArray dnsServers = sourceDns.value(QStringLiteral("servers")).toArray();
    for (const QJsonValue& value : dnsServers) {
        if (!value.isObject()) continue;
        const QString tag = value.toObject().value(QStringLiteral("tag")).toString().trimmed();
        if (!tag.isEmpty()) dnsTags.insert(tag);
    }

    QMap<QString, QStringList> inboundTags;
    for (const QJsonValue& value : sourceInbounds) {
        if (!value.isObject()) continue;
        const QJsonObject inbound = value.toObject();
        const QString tag = inbound.value(QStringLiteral("tag")).toString();
        const QString protocol = inbound.value(QStringLiteral("protocol")).toString().toLower();
        if (tag.isEmpty()) continue;
        QStringList mapped;
        if (protocol == QStringLiteral("socks"))
            mapped.append(QStringLiteral("socks-in"));
        else if (protocol == QStringLiteral("http"))
            mapped.append(QStringLiteral("http-in"));
        else if (protocol == QStringLiteral("mixed")) {
            mapped.append(QStringLiteral("socks-in"));
            mapped.append(QStringLiteral("http-in"));
        }
        if (!mapped.isEmpty()) inboundTags.insert(tag, mapped);
    }

    QJsonObject normalized = sourceRouting;
    const QJsonArray sourceRules = sourceRouting.value(QStringLiteral("rules")).toArray();
    QJsonArray normalizedRules;
    int skippedRules = 0;
    for (const QJsonValue& value : sourceRules) {
        if (!value.isObject()) {
            ++skippedRules;
            continue;
        }
        QJsonObject rule = value.toObject();
        if (rule.contains(QStringLiteral("balancerTag"))) {
            ++skippedRules;
            continue;
        }

        if (rule.value(QStringLiteral("outboundTag")).isString()) {
            const QString originalTag = rule.value(QStringLiteral("outboundTag")).toString();
            if (outboundTags.contains(originalTag)) {
                const QString mappedTag = outboundTags.value(originalTag);
                rule.insert(QStringLiteral("outboundTag"), mappedTag);
                if (mappedTag == QStringLiteral("proxy"))
                    mappedRemoteTags.insert(originalTag);
            } else if (originalTag != QStringLiteral("proxy") &&
                       originalTag != QStringLiteral("direct") &&
                       originalTag != QStringLiteral("block")) {
                ++skippedRules;
                continue;
            }
        }

        if (rule.contains(QStringLiteral("inboundTag"))) {
            QStringList originalInboundTags;
            const QJsonValue inboundValue = rule.value(QStringLiteral("inboundTag"));
            if (inboundValue.isArray()) {
                for (const QJsonValue& tagValue : inboundValue.toArray())
                    if (tagValue.isString()) originalInboundTags.append(tagValue.toString());
            } else if (inboundValue.isString()) {
                originalInboundTags.append(inboundValue.toString());
            }
            QStringList mappedInboundTags;
            for (const QString& originalTag : originalInboundTags) {
                if (inboundTags.contains(originalTag)) {
                    for (const QString& mapped : inboundTags.value(originalTag))
                        if (!mappedInboundTags.contains(mapped)) mappedInboundTags.append(mapped);
                } else if (dnsTags.contains(originalTag)) {
                    if (!mappedInboundTags.contains(originalTag))
                        mappedInboundTags.append(originalTag);
                } else {
                    const QString lower = originalTag.toLower();
                    const QString fallback = lower.contains(QStringLiteral("socks")) ? QStringLiteral("socks-in")
                        : lower.contains(QStringLiteral("http")) ? QStringLiteral("http-in") : QString();
                    if (!fallback.isEmpty() && !mappedInboundTags.contains(fallback))
                        mappedInboundTags.append(fallback);
                }
            }
            if (mappedInboundTags.isEmpty()) {
                ++skippedRules;
                continue;
            }
            QJsonArray mappedArray;
            for (const QString& tag : mappedInboundTags) mappedArray.append(tag);
            rule.insert(QStringLiteral("inboundTag"), mappedArray);
        }
        normalizedRules.append(rule);
    }
    if (sourceRouting.contains(QStringLiteral("rules")))
        normalized.insert(QStringLiteral("rules"), normalizedRules);
    if (skippedRules > 0) {
        warnings.append(QStringLiteral("Skipped %1 imported routing rule(s) that reference unsupported balancers, outbounds, or inbounds.")
            .arg(skippedRules));
    }
    if (mappedRemoteTags.size() > 1) {
        warnings.append(QStringLiteral(
            "Routing references to imported remote outbound tags are mapped to the Instance's selected outbound because CoreDeck selects one Server/Chain per Instance."));
    }
    return normalized;
}
QString verifyTorConfiguration(const QString& executable, const QString& torrcPath, const QString& workingDirectory) {
    QProcess process;
    process.setProgram(executable);
    process.setArguments({QStringLiteral("--verify-config"), QStringLiteral("-f"), torrcPath});
    process.setWorkingDirectory(workingDirectory);
    process.setProcessEnvironment(CoreProcess::buildProcessEnvironment(executable));
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start();
    if (!process.waitForStarted(3000))
        return QStringLiteral("Tor configuration validator could not start: %1").arg(process.errorString());
    if (!process.waitForFinished(10000)) {
        process.kill();
        process.waitForFinished(1000);
        return QStringLiteral("Tor configuration validation timed out.");
    }
    const QString output = QString::fromUtf8(process.readAllStandardError()).trimmed()
        + QStringLiteral("\n") + QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return QStringLiteral("Tor rejected the generated torrc: %1")
            .arg(output.trimmed().isEmpty() ? QStringLiteral("exit code %1").arg(process.exitCode()) : output.trimmed());
    return {};
}

Instance torRuntimeAdapter(const TorService& service) {
    Instance runtime;
    runtime.id = service.id;
    runtime.name = QStringLiteral("Tor Service");
    runtime.coreType = CoreType::Tor; // transient process adapter; never persisted as an Instance
    runtime.socksPort = service.socksPort;
    runtime.httpPort = service.httpPort;
    runtime.autoStart = service.autoStart;
    runtime.optionsJson = service.optionsJson;
    runtime.profileId = {};
    runtime.serverId = {};
    return runtime;
}

// Reproduce Tor's managed-transport startup contract before Tor launches a PT.
// This is diagnostic only: a PT that stays alive after stdin closes is considered
// healthy, matching OnionHop's preflight behavior.
QString preflightTorManagedTransport(const QString& executable, const QString& transports,
                                     const QString& torDirectory, const QString& stateDirectory) {
    if (executable.isEmpty() || transports.isEmpty()) return {};
    if (!QDir().mkpath(stateDirectory))
        return QStringLiteral("Cannot create pluggable-transport state directory: %1").arg(stateDirectory);
    QProcess process;
    process.setProgram(executable);
    process.setWorkingDirectory(torDirectory);
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("TOR_PT_MANAGED_TRANSPORT_VER"), QStringLiteral("1"));
    environment.insert(QStringLiteral("TOR_PT_STATE_LOCATION"), stateDirectory);
    environment.insert(QStringLiteral("TOR_PT_EXIT_ON_STDIN_CLOSE"), QStringLiteral("1"));
    environment.insert(QStringLiteral("TOR_PT_CLIENT_TRANSPORTS"), transports);
#ifdef Q_OS_WIN
    QStringList paths{torDirectory, QFileInfo(executable).absolutePath(),
                       QDir(torDirectory).filePath(QStringLiteral("pluggable_transports"))};
    const QString existingPath = environment.value(QStringLiteral("PATH"));
    if (!existingPath.isEmpty()) paths.append(existingPath.split(QDir::listSeparator(), Qt::SkipEmptyParts));
    environment.insert(QStringLiteral("PATH"), paths.join(QDir::listSeparator()));
#else
    QStringList paths{torDirectory, QFileInfo(executable).absolutePath(),
                       QDir(torDirectory).filePath(QStringLiteral("pluggable_transports"))};
    const QString existingPath = environment.value(QStringLiteral("LD_LIBRARY_PATH"));
    if (!existingPath.isEmpty()) paths.append(existingPath.split(QLatin1Char(':'), Qt::SkipEmptyParts));
    environment.insert(QStringLiteral("LD_LIBRARY_PATH"), paths.join(QLatin1Char(':')));
#endif
    process.setProcessEnvironment(environment);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start();
    if (!process.waitForStarted(3000))
        return QStringLiteral("Cannot start %1: %2").arg(QFileInfo(executable).fileName(), process.errorString());
    process.closeWriteChannel();
    if (!process.waitForFinished(4000)) {
        process.kill();
        process.waitForFinished(1000);
        return {}; // It stayed alive: the managed-transport startup handshake succeeded.
    }
    const QString output = QString::fromUtf8(process.readAllStandardError()).trimmed()
        + QStringLiteral("\n") + QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    if (process.exitCode() == 0) return {};
    return QStringLiteral("%1 exited with status %2: %3")
        .arg(QFileInfo(executable).fileName()).arg(process.exitCode())
        .arg(output.trimmed().isEmpty() ? QStringLiteral("no diagnostic output") : output.trimmed());
}

} // namespace

ApplicationController::ApplicationController(QObject* parent)
    : QObject(parent)
    , settings_(new QSettings(this))
{
    qDebug() << "ApplicationController: Initializing...";

    // Initialize database and repositories
    QString dbPath = StoragePaths::dataDirectory() + "/coredeck.db";
    db_ = std::make_unique<DatabaseConnection>(dbPath);
    if (!db_->isOpen()) {
        qCritical() << "Failed to open database:" << db_->lastError();
        return;
    }

    // Share the database connection with repositories
    QSqlDatabase sharedDb = db_->database();
    instanceRepository_ = std::make_unique<InstanceRepository>(sharedDb);
    torServiceRepository_ = std::make_unique<TorServiceRepository>(sharedDb);
    profileRepository_ = std::make_unique<ProfileRepository>(sharedDb);

    if (!instanceRepository_->isOpen() || !torServiceRepository_->isOpen() || !profileRepository_->isOpen()) {
        qCritical() << "Failed to open repositories";
        return;
    }

    if (!migrateLegacyTorInstances()) {
        qCritical() << "Failed to migrate legacy Tor Instances:" << torServiceRepository_->lastError();
        return;
    }

    instanceRegistry_ = std::make_unique<InstanceRegistry>();
    coreProcessManager_ = std::make_unique<CoreProcessManager>(this);
    warpManager_ = std::make_unique<WarpManager>();
    warpEndpointScanner_ = std::make_unique<WarpEndpointScanner>();
    connect(warpEndpointScanner_.get(), &WarpEndpointScanner::resultsChanged, this, &ApplicationController::emitUiDataChanged);
    connect(warpEndpointScanner_.get(), &WarpEndpointScanner::scanFinished, this, [this](const QVariantList& results) {
        const bool reachable = std::any_of(results.cbegin(), results.cend(), [](const QVariant& value) {
            return value.toMap().value(QStringLiteral("reachable")).toBool();
        });
        emit operationCompleted(reachable, reachable
            ? QStringLiteral("WARP endpoint TCP scan completed. Select a reachable endpoint, then verify the actual MASQUE tunnel with Check exit IP.")
            : QStringLiteral("No endpoint completed a TCP connection. TCP reachability alone is not a MASQUE tunnel test."));
        emitUiDataChanged();
    });
    connect(warpManager_.get(), &WarpManager::operationFinished, this,
        [this](bool success, const QString& message) {
            emit operationCompleted(success, message);
            emitUiDataChanged();
        });
    connect(warpManager_.get(), &WarpManager::accountChanged, this, &ApplicationController::emitUiDataChanged);
    connect(warpManager_.get(), &WarpManager::busyChanged, this, &ApplicationController::emitUiDataChanged);
    connect(this, &ApplicationController::proxyFetchFinished, this,
        [this](int requestId, bool ok, int status, const QString& body) {
            onTorSocksVerificationFinished(requestId, ok, status, body);
        });
    // Keep DNS/TCP/TLS bridge probes and timers on a dedicated event loop.
    torBridgeScannerThread_ = new QThread(this);
    torBridgeScanner_ = new TorBridgeScanner;
    torBridgeScanner_->moveToThread(torBridgeScannerThread_);
    connect(torBridgeScannerThread_, &QThread::finished, torBridgeScanner_, &QObject::deleteLater);
    torBridgeSourceClient_ = std::make_unique<TorBridgeSourceClient>(this);
    connect(torBridgeScanner_, &TorBridgeScanner::progressChanged, this, &ApplicationController::torBridgeScanProgress);
    connect(torBridgeScanner_, &TorBridgeScanner::bridgeResult, this, &ApplicationController::torBridgeResult);
    connect(torBridgeScanner_, &TorBridgeScanner::finished, this, &ApplicationController::torBridgeScanFinished);
    torBridgeScannerThread_->start();
    connect(torBridgeSourceClient_.get(), &TorBridgeSourceClient::sourceFetched, this, &ApplicationController::torBridgeSourceFetched);
    connect(torBridgeSourceClient_.get(), &TorBridgeSourceClient::progressChanged, this, &ApplicationController::torBridgeSourceProgress);

    // Load instances into registry
    auto instances = instanceRepository_->all();
    for (const auto& instance : instances) {
        if (instance.coreType != CoreType::Tor) instanceRegistry_->add(instance);
    }
    if (const auto torService = torServiceRepository_->load())
        instanceRegistry_->add(torRuntimeAdapter(*torService));

    // InstanceRegistry doesn't have signals - state changes come from CoreProcess
    // We'll connect to CoreProcess signals when starting processes

    // Start instances marked with autoStart=true on application launch
    startAllInstances();


    // Load settings
    loadSettings();

    // Detect network changes using a privacy-preserving hash of active
    // interface names and address prefixes. Raw local addresses are never
    // persisted; the fingerprint only namespaces last-known-good routes.
    lastNetworkFingerprint_ = ConnectionIntelligence::networkFingerprint();
    networkFingerprintTimer_ = new QTimer(this);
    connect(networkFingerprintTimer_, &QTimer::timeout, this, [this] {
        const QString currentFingerprint = ConnectionIntelligence::networkFingerprint();
        if (currentFingerprint.isEmpty()) return;
        if (lastNetworkFingerprint_.isEmpty()) {
            lastNetworkFingerprint_ = currentFingerprint;
            return;
        }
        if (currentFingerprint != lastNetworkFingerprint_) {
            lastNetworkFingerprint_ = currentFingerprint;
            emit networkFingerprintChanged(currentFingerprint);
        }
    });
    networkFingerprintTimer_->start(15000);

    // Restore the standalone WARP runtime only when explicitly enabled.
    if (warpManager_ && warpManager_->isRegistered()
        && settings_->value(QStringLiteral("warp/serviceAutoStart"), false).toBool())
        startWarpServiceCore();

    // Refresh initial models
    refreshModels();

    // Poll traffic only while running Instances need live statistics.
    // Model changes are emitted by the operations and CoreProcess signals themselves. 
    QTimer* statsTimer = new QTimer(this);
    connect(statsTimer, &QTimer::timeout, this, &ApplicationController::refreshTrafficData);
    statsTimer->start(2000);

    // Subscription auto-refresh timer
    subscriptionRefreshTimer_ = new QTimer(this);
    connect(subscriptionRefreshTimer_, &QTimer::timeout, this, &ApplicationController::checkSubscriptionAutoRefresh);
    subscriptionRefreshTimer_->start(60000); // Check every minute

    // Process stats timer (CPU/Memory)
    processStatsTimer_ = new QTimer(this);
    connect(processStatsTimer_, &QTimer::timeout, this, &ApplicationController::refreshProcessStats);
    processStatsTimer_->start(3000); // Update every 3 seconds

    qDebug() << "ApplicationController: Initialization complete";
}

ApplicationController::~ApplicationController() {
    if (torBridgeScannerThread_) {
        if (torBridgeScanner_)
            QMetaObject::invokeMethod(torBridgeScanner_, "cancel", Qt::BlockingQueuedConnection);
        torBridgeScannerThread_->quit();
        torBridgeScannerThread_->wait();
        torBridgeScanner_ = nullptr;
        torBridgeScannerThread_ = nullptr;
    }
    saveSettings();

    // Clean up latency probes
    for (auto* probe : latencyActiveProbes_) {
        probe->deleteLater();
    }
    latencyActiveProbes_.clear();

    // Clean up network replies
    for (auto reply : trafficReplies_) {
        reply->abort();
        reply->deleteLater();
    }
    trafficReplies_.clear();
}

QStringList ApplicationController::supportedServerProtocolsFromUi() const
{
    QStringList protocols;
    for (const auto& capability : CoreCapabilityRegistry::all()) {
        if (capability.runtimeService || !capability.capabilitiesKnown)
            continue;
        for (const auto& protocol : capability.protocols) {
            if (!protocols.contains(protocol))
                protocols.append(protocol);
        }
    }

    // Server-editor options must reflect the selected sing-box runtime. Do
    // not leak fork-only protocol entries into installations using upstream
    // sing-box.
    bool useSingBoxLx = settings_ &&
        settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool();
    if (useSingBoxLx) {
        const SingBoxAdapter adapter;
        const QString executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
        const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
        useSingBoxLx = runtime.valid && runtime.singBoxLx;
    }
    const auto singBoxRuntime = CoreCapabilityRegistry::forSingBoxRuntime(useSingBoxLx);
    for (const auto& protocol : singBoxRuntime.protocols) {
        if (!protocols.contains(protocol))
            protocols.append(protocol);
    }
    return protocols;
}


QVariantMap ApplicationController::torService() const {
    QVariantMap map;
    const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
    if (!service) {
        map.insert(QStringLiteral("id"), QString());
        map.insert(QStringLiteral("enabled"), false);
        map.insert(QStringLiteral("name"), QStringLiteral("Tor"));
        map.insert(QStringLiteral("running"), false);
        map.insert(QStringLiteral("socksPort"), 0);
        map.insert(QStringLiteral("httpPort"), 0);
        map.insert(QStringLiteral("bootstrapPercent"), 0);
        map.insert(QStringLiteral("bootstrapped"), false);
        map.insert(QStringLiteral("exitIp"), QString());
        map.insert(QStringLiteral("socksVerified"), false);
        map.insert(QStringLiteral("options"), QStringLiteral("{}"));
        return map;
    }
    const Instance* runtime = instanceRegistry_ ? instanceRegistry_->find(service->id) : nullptr;
    const InstanceState state = runtime ? runtime->state : InstanceState::Stopped;
    map.insert(QStringLiteral("id"), service->id.toString(QUuid::WithoutBraces));
    map.insert(QStringLiteral("enabled"), true);
    map.insert(QStringLiteral("name"), QStringLiteral("Tor"));
    map.insert(QStringLiteral("core"), QStringLiteral("tor"));
    map.insert(QStringLiteral("running"), state == InstanceState::Running || state == InstanceState::Starting);
    map.insert(QStringLiteral("state"), instanceStateName(state));
    map.insert(QStringLiteral("socksPort"), service->socksPort);
    map.insert(QStringLiteral("httpPort"), service->httpPort);
    map.insert(QStringLiteral("autoStart"), service->autoStart);
    map.insert(QStringLiteral("bootstrapPercent"), torBootstrapPercent_.value(service->id, 0));
    map.insert(QStringLiteral("bootstrapped"), torBootstrapPercent_.value(service->id, 0) >= 100);
    map.insert(QStringLiteral("exitIp"), torVerifiedExitIps_.value(service->id));
    map.insert(QStringLiteral("socksVerified"), torBootstrapPercent_.value(service->id, 0) >= 100
        && !torVerifiedExitIps_.value(service->id).isEmpty());
    map.insert(QStringLiteral("options"), service->optionsJson);
    map.insert(QStringLiteral("uploadTotal"), trafficCounters_.value(service->id).first);
    map.insert(QStringLiteral("downloadTotal"), trafficCounters_.value(service->id).second);
    return map;
}

QString ApplicationController::createTorServiceFromUi() {
    if (const auto existing = torServiceRepository_->load())
        return existing->id.toString(QUuid::WithoutBraces);
    PortAllocator allocator;
    const auto ports = allocator.findAvailable(allManagedInstances());
    if (!ports) {
        emit operationCompleted(false, QStringLiteral("No free local port pair is available for Tor."));
        return {};
    }
    TorService service;
    service.id = QUuid::createUuid();
    service.socksPort = ports->socks;
    service.httpPort = ports->http;
    service.autoStart = false;
    service.optionsJson = settings_->value(QStringLiteral("cores/torRuntimeOptions"), QStringLiteral("{}")).toString();
    if (service.optionsJson.trimmed().isEmpty()) service.optionsJson = QStringLiteral("{}");
    if (!torServiceRepository_->save(service)) {
        emit operationCompleted(false, QStringLiteral("Unable to create Tor service: %1").arg(torServiceRepository_->lastError()));
        return {};
    }
    instanceRegistry_->add(torRuntimeAdapter(service));
    emit operationCompleted(true, QStringLiteral("Tor service created. Configure bridges and start it from the Tor page."));
    emitUiDataChanged();
    return service.id.toString(QUuid::WithoutBraces);
}

void ApplicationController::startTorServiceFromUi() {
    const auto service = torServiceRepository_->load();
    if (!service) {
        emit operationCompleted(false, QStringLiteral("Create the Tor service before starting it."));
        return;
    }
    const Instance* runtime = instanceRegistry_->find(service->id);
    if (runtime && (runtime->state == InstanceState::Starting || runtime->state == InstanceState::Running))
        return;
    startInstanceCore(service->id);
}

void ApplicationController::stopTorServiceFromUi() {
    const auto service = torServiceRepository_->load();
    if (!service) return;
    if (!stopInstanceCore(service->id)) {
        emit operationCompleted(false, QStringLiteral("Tor shutdown was refused because a dependent Instance graph could not be resolved safely. Stop all dependent Instances or use Stop All."));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Tor service and dependent Instances are stopping."));
    emitUiDataChanged();
}

bool ApplicationController::saveTorServiceSettingsFromUi(int socksPort, int httpPort, bool autoStart, const QString& optionsJson) {
    auto service = torServiceRepository_->load();
    if (!service) {
        emit operationCompleted(false, QStringLiteral("Create the Tor service first."));
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument options = QJsonDocument::fromJson(optionsJson.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !options.isObject()) {
        emit operationCompleted(false, QStringLiteral("Tor settings must be a valid JSON object."));
        return false;
    }
    if (socksPort < 1 || socksPort > 45535 || httpPort < 1 || httpPort > 65535 || socksPort == httpPort
        || socksPort + 20000 == httpPort) {
        emit operationCompleted(false, QStringLiteral("Tor SOCKS and HTTP ports must be valid and distinct."));
        return false;
    }
    const Instance* runtime = instanceRegistry_->find(service->id);
    const bool running = runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed;
    if (running && (service->socksPort != socksPort || service->httpPort != httpPort)) {
        emit operationCompleted(false, QStringLiteral("Stop Tor before changing its proxy ports."));
        return false;
    }
    const quint16 requestedSocks = static_cast<quint16>(socksPort);
    const quint16 requestedHttp = static_cast<quint16>(httpPort);
    PortAllocator allocator;
    const bool portsUnchanged = service->socksPort == requestedSocks && service->httpPort == requestedHttp;
    if (!(running && portsUnchanged)
        && !allocator.reserveSpecific({requestedSocks, requestedHttp,
                static_cast<quint16>(requestedSocks + 20000)}, allManagedInstances(), service->id)) {
        emit operationCompleted(false, QStringLiteral("One or more Tor ports are already in use."));
        return false;
    }
    service->socksPort = requestedSocks;
    service->httpPort = requestedHttp;
    service->autoStart = autoStart;
    service->optionsJson = optionsJson;
    if (!torServiceRepository_->save(*service)) {
        emit operationCompleted(false, QStringLiteral("Unable to save Tor settings: %1").arg(torServiceRepository_->lastError()));
        return false;
    }
    emit operationCompleted(true, running
        ? QStringLiteral("Tor settings saved; restart the service to apply runtime changes.")
        : QStringLiteral("Tor settings saved."));
    emitUiDataChanged();
    return true;
}


QVariantList ApplicationController::servers() const {
    return prepareServersModel();
}

QVariantList ApplicationController::subscriptions() const {
    return prepareSubscriptionsModel();
}

QString ApplicationController::activeProfileId() const {
    return activeProfileId_;
}

void ApplicationController::setActiveProfileId(const QString& profileId) {
    if (activeProfileId_ != profileId) {
        activeProfileId_ = profileId;
        saveSettings();
        emit activeProfileIdChanged();
        emit uiDataChanged();
    }
}

int ApplicationController::themeMode() const {
    return themeMode_;
}

void ApplicationController::setThemeMode(int mode) {
    if (themeMode_ != mode) {
        themeMode_ = mode;
        settings_->setValue("ui/themeMode", mode);
        emit themeModeChanged();
    }
}

bool ApplicationController::toolbarVisible() const {
    return toolbarVisible_;
}

void ApplicationController::setToolbarVisible(bool visible) {
    if (toolbarVisible_ != visible) {
        toolbarVisible_ = visible;
        settings_->setValue("ui/toolbarVisible", visible);
        emit toolbarVisibleChanged();
    }
}

int ApplicationController::toolbarStyle() const {
    return toolbarStyle_;
}

void ApplicationController::setToolbarStyle(int style) {
    if (toolbarStyle_ != style) {
        toolbarStyle_ = style;
        settings_->setValue("ui/toolbarStyle", style);
        emit toolbarStyleChanged();
    }
}

void ApplicationController::emitUiDataChanged() {
    // Coalesce bursts (test results, bulk edits): one UI rebuild per interval at most.
    if (uiUpdatePending_) return;
    uiUpdatePending_ = true;
    QTimer::singleShot(250, this, [this] { uiUpdatePending_ = false; emit uiDataChanged(); });
}

void ApplicationController::refreshModels() {
    emitUiDataChanged();
}

// Instance Management

void ApplicationController::startInstance(const QUuid& instanceId) {
    auto instanceOpt = findManagedInstance(instanceId);
    if (instanceOpt && instanceOpt->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor is a standalone service; use the Tor service controls."));
        return;
    }
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, "Instance not found");
        return;
    }

    const Instance* regInstance = instanceRegistry_->find(instanceId);
    if (!regInstance || !instanceActions::canStart(regInstance->state)) {
        emit operationCompleted(false, "Instance cannot be started in current state");
        return;
    }

    startInstanceCore(instanceId);
}

void ApplicationController::stopInstance(const QUuid& instanceId) {
    const auto managed = findManagedInstance(instanceId);
    if (managed && managed->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor is a standalone service; use the Tor service controls."));
        return;
    }
    const Instance* regInstance = instanceRegistry_->find(instanceId);
    if (!regInstance || !instanceActions::canStop(regInstance->state)) {
        emit operationCompleted(false, QStringLiteral("Instance cannot be stopped in current state"));
        return;
    }

    // stopInstanceCore validates the complete reverse dependency closure
    // before issuing any stop request. It refuses to close an upstream
    // listener if a dependent graph cannot be resolved.
    if (!stopInstanceCore(instanceId)) {
        emit operationCompleted(false, QStringLiteral("Instance shutdown was refused because its dependent graph could not be resolved safely. Repair the affected Chain/SOCKS references or use Stop All to stop every process."));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Instance and all dependent Instances are stopping in dependent-first order."));
}

void ApplicationController::restartInstance(const QUuid& instanceId) {
    const auto managed = findManagedInstance(instanceId);
    if (managed && managed->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Use the Tor service controls to restart Tor."));
        return;
    }
    CoreProcess* process = coreProcessManager_->find(instanceId);
    if (!process || process->state() == InstanceState::Stopped || process->state() == InstanceState::Failed) {
        startInstanceCore(instanceId);
        return;
    }
    connect(process, &CoreProcess::finished, this,
        [this, instanceId](int, QProcess::ExitStatus) { startInstanceCore(instanceId); },
        Qt::SingleShotConnection);
    if (process->isRunning()) coreProcessManager_->stop(instanceId, 1000);
}

void ApplicationController::toggleAutoStart(const QUuid& instanceId) {
    auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, "Instance not found");
        return;
    }
    auto instance = instanceOpt.value();

    instance.autoStart = !instance.autoStart;
    if (saveManagedInstance(instance)) {
        emit operationCompleted(true, instance.autoStart ? "Auto-start enabled" : "Auto-start disabled");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to update instance");
    }
}

void ApplicationController::startAllInstances() {
    // Called on app startup - only start instances with autoStart=true
    auto instances = allManagedInstances();
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (instance.autoStart && regInstance && instanceActions::canStart(regInstance->state))
            startInstanceCore(instance.id);
    }
    emit operationCompleted(true, "Starting all auto-start Instances and enabled services");
}

void ApplicationController::startAllInstancesFromUi() {
    // Called from UI - start ALL instances that can be started
    auto instances = instanceRepository_->all();
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (regInstance && instanceActions::canStart(regInstance->state)) {
            startInstanceCore(instance.id);
        }
    }
    emit operationCompleted(true, "Starting all instances");
}

void ApplicationController::stopAllInstances() {
    const QList<Instance> instances = allManagedInstances();
    QHash<QUuid, QList<QUuid>> dependencies;
    QStringList dependencyWarnings;
    for (const Instance& instance : instances) {
        if (instance.serverId.isNull()) continue;
        const auto profileServers = profileRepository_->servers(instance.profileId);
        if (!profileRepository_->lastError().isEmpty()) {
            dependencyWarnings.append(QStringLiteral("%1: %2").arg(instance.name, profileRepository_->lastError()));
            continue;
        }
        const auto resolved = collectServerInstanceDependencies(profileServers, instance);
        if (!resolved.error.isEmpty()) dependencyWarnings.append(
            QStringLiteral("%1: %2").arg(instance.name, resolved.error));
        else dependencies.insert(instance.id, resolved.instanceIds);
    }
    const InstanceStopOrderResult order = resolveInstanceStopOrder(instances, dependencies);
    dependencyWarnings.append(order.errors);
    if (dependencyWarnings.isEmpty()) {
        for (const QUuid& instanceId : order.stopOrder) {
            const Instance* regInstance = instanceRegistry_->find(instanceId);
            if (regInstance && instanceActions::canStop(regInstance->state))
                stopInstanceCore(instanceId, false);
        }
        emit operationCompleted(true, QStringLiteral("Stopping all Instances and Tor in dependent-first order."));
        return;
    }

    // A broken graph must not turn Stop All into a no-op. No valid partial
    // order exists, so dispatch stop to every running process in this same
    // event-loop turn. This does not enable a direct fallback; it closes all
    // local listeners rather than preserving an arbitrary subset.
    for (const Instance& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (regInstance && instanceActions::canStop(regInstance->state))
            stopInstanceCore(instance.id, false);
    }
    emit operationCompleted(false, QStringLiteral("Dependency graph was invalid; shutdown was requested for every running process without using a partial order: %1")
        .arg(dependencyWarnings.join(QStringLiteral("; "))));
}


// Server Management

void ApplicationController::importServers(const QString& profileId, const QString& shareLinks) {
    QStringList links = shareLinks.split('\n', Qt::SkipEmptyParts);
    int imported = 0;

    QUuid profileUuid(profileId);
    ::coredeck::ShareLinkParser parser;
    for (const QString& link : links) {
        auto parsed = parser.parse(link.trimmed(), profileUuid);
        if (parsed.server.has_value()) {
            Server server = parsed.server.value();
            server.id = QUuid::createUuid();
            server.name = server.name.isEmpty() ? generateUniqueServerName("Imported", profileId) : server.name;

            if (profileRepository_->saveServer(server)) {
                imported++;
            }
        }
    }

    if (imported > 0) {
        emit operationCompleted(true, QString("Imported %1 server(s)").arg(imported));
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "No valid servers found in input");
    }
}

void ApplicationController::importXrayConfig(const QString& profileId, const QString& jsonText) {
    if (jsonText.trimmed().isEmpty()) {
        emit operationCompleted(false, "Empty configuration");
        return;
    }

    const QUuid profileUuid(profileId);
    const auto existingServers = profileRepository_->servers(profileUuid);
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    Profile importedProfile;
    bool profileFound = false;
    for (const auto& profile : profileRepository_->profiles()) {
        if (profile.id == profileUuid) {
            importedProfile = profile;
            profileFound = true;
            break;
        }
    }
    if (!profileFound) {
        emit operationCompleted(false, QStringLiteral("Profile not found"));
        return;
    }

    ::coredeck::XrayConfigImporter importer;
    const auto result = importer.import(jsonText);

    if (!result.ok) {
        emit operationCompleted(false, result.error);
        return;
    }

    int imported = 0;
    int skipped = 0;
    int unsupported = 0;
    int chainCount = 0;
    QStringList chainWarnings;

    QMap<QString, QStringList> dependencyMap;
    QMap<QString, QStringList> reverseDependencyMap;
    for (const auto& hop : result.chainHops) {
        dependencyMap.insert(hop.outboundTag, hop.dialerProxyTags);
        for (const QString& dependency : hop.dialerProxyTags)
            reverseDependencyMap[dependency].append(hop.outboundTag);
    }

    QSet<QString> selectableTags;
    for (const auto& outbound : result.outbounds) {
        if (outbound.selectable)
            selectableTags.insert(outbound.originalTag);
    }

    // Do not import an outbound whose dialer dependency cannot itself be
    // represented as a selectable Xray Server. Propagate this through the
    // dependency graph so no selectable-looking server retains a dangling tag.
    QSet<QString> invalidDependentTags;
    bool invalidSetChanged = true;
    while (invalidSetChanged) {
        invalidSetChanged = false;
        for (auto it = dependencyMap.cbegin(); it != dependencyMap.cend(); ++it) {
            if (invalidDependentTags.contains(it.key()))
                continue;
            const QStringList& dependencies = it.value();
            if (dependencies.size() != 1 ||
                !selectableTags.contains(dependencies.value(0)) ||
                invalidDependentTags.contains(dependencies.value(0))) {
                invalidDependentTags.insert(it.key());
                invalidSetChanged = true;
            }
        }
    }
    for (const QString& tag : invalidDependentTags) {
        const QString dependency = dependencyMap.value(tag).value(0, QStringLiteral("<missing>"));
        chainWarnings.append(QStringLiteral(
            "Skipped outbound '%1': required proxy dependency '%2' is not selectable or cannot be chained.")
            .arg(tag, dependency));
    }

    // Build the complete Profile import in memory first. Nothing is written
    // until every regular Server and generated Chain has been validated.
    QList<Server> importedRecords;
    QMap<QString, QUuid> importedTagIds;
    for (const auto& importedOutbound : result.outbounds) {
        if (!importedOutbound.selectable) {
            skipped++;
            if (!importedOutbound.unsupportedReason.isEmpty())
                unsupported++;
            continue;
        }
        if (invalidDependentTags.contains(importedOutbound.originalTag)) {
            ++skipped;
            ++unsupported;
            continue;
        }

        Server server;
        const QString serverIdStr = result.tagToServerId.value(importedOutbound.originalTag);
        server.id = serverIdStr.isEmpty() ? QUuid::createUuid() : QUuid(serverIdStr);
        if (server.id.isNull()) server.id = QUuid::createUuid();
        server.profileId = profileUuid;
        server.name = importedOutbound.name.isEmpty() ? importedOutbound.originalTag : importedOutbound.name;
        server.protocol = importedOutbound.protocol;
        server.address = importedOutbound.address;
        server.port = importedOutbound.port;
        server.settingsJson = importedOutbound.settingsJson;
        server.enabled = true;
        server.sortOrder = existingServers.size() + importedRecords.size();
        importedTagIds.insert(importedOutbound.originalTag, server.id);
        importedRecords.append(server);
        imported++;
    }

    // Keep each imported outbound's immediate dial-through dependency on the
    // Server record too. Selecting the dependent outbound directly must resolve
    // the same ordered hops as selecting the generated Chain entry.
    QMap<QUuid, QString> importedIdTags;
    for (auto it = importedTagIds.cbegin(); it != importedTagIds.cend(); ++it)
        importedIdTags.insert(it.value(), it.key());
    for (auto& server : importedRecords) {
        if (server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0)
            continue;
        const QString tag = importedIdTags.value(server.id);
        const QStringList dependencyTags = dependencyMap.value(tag);
        if (dependencyTags.isEmpty())
            continue;
        QJsonParseError settingsError;
        const QJsonDocument settingsDocument = QJsonDocument::fromJson(server.settingsJson.toUtf8(), &settingsError);
        if (settingsError.error != QJsonParseError::NoError || !settingsDocument.isObject()) {
            emit operationCompleted(false, QStringLiteral("Imported outbound '%1' has invalid saved settings JSON.").arg(tag));
            return;
        }
        QJsonArray dialerServerIds;
        for (const QString& dependencyTag : dependencyTags) {
            const QUuid dependencyId = importedTagIds.value(dependencyTag);
            if (dependencyId.isNull()) {
                emit operationCompleted(false, QStringLiteral("Imported outbound '%1' has an unresolved dial-through dependency '%2'.").arg(tag, dependencyTag));
                return;
            }
            dialerServerIds.append(dependencyId.toString(QUuid::WithoutBraces));
        }
        QJsonObject settings = settingsDocument.object();
        settings.insert(QStringLiteral("dialerServerIds"), dialerServerIds);
        server.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
    }

    if (!result.chainHops.isEmpty()) {
        QSet<QString> selectableImportedTags;
        for (auto it = importedTagIds.cbegin(); it != importedTagIds.cend(); ++it)
            selectableImportedTags.insert(it.key());

        QSet<QString> chainEnds;
        for (const QString& tag : selectableImportedTags) {
            if (!reverseDependencyMap.contains(tag))
                chainEnds.insert(tag);
        }

        QSet<QString> visitedInChains;
        for (const QString& endTag : chainEnds) {
            if (visitedInChains.contains(endTag))
                continue;

            QList<QUuid> chainIds;
            QString currentTag = endTag;
            QSet<QString> currentChainVisited;
            bool complete = true;

            while (true) {
                if (currentChainVisited.contains(currentTag)) {
                    complete = false;
                    chainWarnings.append(QStringLiteral("Skipped cyclic imported Chain ending at '%1'.").arg(endTag));
                    break;
                }
                currentChainVisited.insert(currentTag);

                const QUuid serverId = importedTagIds.value(currentTag);
                if (serverId.isNull()) {
                    complete = false;
                    chainWarnings.append(QStringLiteral("Skipped imported Chain '%1': dependency '%2' is not a selectable Xray Server.").arg(endTag, currentTag));
                    break;
                }
                chainIds.prepend(serverId);
                visitedInChains.insert(currentTag);

                const QStringList dependencies = dependencyMap.value(currentTag);
                if (dependencies.isEmpty())
                    break;
                if (dependencies.size() != 1) {
                    complete = false;
                    chainWarnings.append(QStringLiteral("Skipped imported Chain '%1': outbound '%2' has multiple proxy dependencies.").arg(endTag, currentTag));
                    break;
                }
                currentTag = dependencies.first();
            }

            if (!complete || chainIds.size() < 2)
                continue;

            Server chainServer;
            chainServer.id = QUuid::createUuid();
            chainServer.profileId = profileUuid;
            chainServer.name = QStringLiteral("Imported Chain %1").arg(chainCount + 1);
            chainServer.protocol = QStringLiteral("chain");
            chainServer.address = QStringLiteral("chain");
            chainServer.port = 1;
            chainServer.enabled = true;
            chainServer.sortOrder = existingServers.size() + importedRecords.size();

            QJsonArray serverIdsArray;
            for (const QUuid& id : chainIds)
                serverIdsArray.append(id.toString(QUuid::WithoutBraces));
            chainServer.settingsJson = QString::fromUtf8(QJsonDocument(
                QJsonObject{{QStringLiteral("serverIds"), serverIdsArray}}
            ).toJson(QJsonDocument::Compact));
            importedRecords.append(chainServer);
            ++chainCount;
        }
    }

    if (importedRecords.isEmpty()) {
        QString message = QStringLiteral("No importable Xray Servers or Chains were found.");
        if (!chainWarnings.isEmpty())
            message += QStringLiteral(" ") + chainWarnings.join(QStringLiteral(" "));
        emit operationCompleted(false, message);
        return;
    }

    // Persist source DNS/routing at Profile scope. Inbounds are regenerated
    // for every Instance because local listeners and ports are Instance-owned.
    if (!result.dns.isEmpty())
        importedProfile.dnsJson = QString::fromUtf8(QJsonDocument(result.dns).toJson(QJsonDocument::Compact));
    QStringList routingWarnings;
    if (!result.routing.isEmpty()) {
        const QJsonObject normalizedRouting = remapImportedRoutingForCoreDeck(
            result.routing, result.inbounds, result.dns, result.outbounds, routingWarnings);
        importedProfile.routingRulesJson = QString::fromUtf8(
            QJsonDocument(normalizedRouting).toJson(QJsonDocument::Compact));
    }

    if (!profileRepository_->saveProfileAndServersAtomically(importedProfile, importedRecords)) {
        emit operationCompleted(false,
            QStringLiteral("Xray import was rolled back: %1").arg(profileRepository_->lastError()));
        return;
    }

    QString message = QString("Imported %1 server(s)").arg(imported);
    if (skipped > 0) {
        message += QString(", skipped %1 unusable/infrastructure outbound(s)").arg(skipped);
    }
    if (unsupported > 0) {
        message += QString(", %1 unsupported").arg(unsupported);
    }
    if (chainCount > 0) {
        message += QString(", created %1 chain(s)").arg(chainCount);
    }
    QStringList allWarnings = result.warnings;
    allWarnings.append(chainWarnings);
    allWarnings.append(routingWarnings);
    if (!result.inbounds.isEmpty()) {
        allWarnings.append(QStringLiteral(
            "Imported inbounds were not copied: CoreDeck generates independent local listeners and ports for each Instance."));
    }
    QStringList unsupportedRoutingFields;
    for (auto it = result.routing.constBegin(); it != result.routing.constEnd(); ++it) {
        if (it.key() != QStringLiteral("domainStrategy") && it.key() != QStringLiteral("rules"))
            unsupportedRoutingFields.append(it.key());
    }
    if (!unsupportedRoutingFields.isEmpty()) {
        allWarnings.append(QStringLiteral("Profile routing fields not yet applied to generated Xray configs: %1.")
            .arg(unsupportedRoutingFields.join(QStringLiteral(", "))));
    }
    if (!result.policy.isEmpty() || !result.log.isEmpty()) {
        allWarnings.append(QStringLiteral(
            "Root-level policy/log settings are not applied yet; CoreDeck keeps its own per-Instance runtime policy and log level."));
    }
    if (!allWarnings.isEmpty())
        message += QString("; warnings: %1").arg(allWarnings.join("; "));

    emit operationCompleted(true, message);
    emitUiDataChanged();
}

void ApplicationController::importXrayConfigFromFile(const QString& profileId, const QUrl& fileUrl) {
    QString filePath = fileUrl.toLocalFile();
    if (filePath.isEmpty()) {
        emit operationCompleted(false, "Invalid file path");
        return;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit operationCompleted(false, QString("Cannot open file: %1").arg(file.errorString()));
        return;
    }

    QString jsonText = file.readAll();
    file.close();

    importXrayConfig(profileId, jsonText);
}

void ApplicationController::pinServer(const QString& profileId, const QString& serverId, bool pinned) {
    QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    Server server;
    for (const auto& s : servers) {
        if (s.id.toString(QUuid::WithoutBraces) == serverId) {
            server = s;
            break;
        }
    }
    if (server.id.isNull()) return;

    server.pinned = pinned;
    if (profileRepository_->saveServer(server)) {
        emitUiDataChanged();
    }
}

void ApplicationController::toggleServerEnabled(const QString& profileId, const QString& serverId, bool enabled) {
    QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    Server server;
    for (const auto& s : servers) {
        if (s.id.toString(QUuid::WithoutBraces) == serverId) {
            server = s;
            break;
        }
    }
    if (server.id.isNull()) return;

    server.enabled = enabled;
    if (profileRepository_->saveServer(server)) {
        emitUiDataChanged();
    }
}

void ApplicationController::testServerLatency(const QString& profileId, const QString& serverId) {
    if (!latencyBatchActive_) { latencyTotal_ = 0; latencyCompleted_ = 0; latencyBatchActive_ = true; }
    ++latencyTotal_;
    latencyQueue_.enqueue({profileId, serverId});
    processLatencyQueue();
}

void ApplicationController::testServerTunnel(const QString& profileId, const QString& serverId) {
    runServerProbe(profileId, serverId, false);
}

void ApplicationController::testServerSpeedFromUi(const QString& profileId, const QString& serverId) {
    runServerProbe(profileId, serverId, true);
}

QVariantList ApplicationController::serverTestHistoryFromUi(const QString& serverId, int limit) const {
    const QUuid id(serverId);
    if (id.isNull() || limit < 1 || limit > 500)
        return {};
    const auto history = profileRepository_->serverTestHistory(id, limit);
    QVariantList rows;
    rows.reserve(history.size());
    for (const auto& item : history) {
        rows.append(QVariantMap{
            {QStringLiteral("id"), item.id},
            {QStringLiteral("mode"), item.mode},
            {QStringLiteral("status"), item.status},
            {QStringLiteral("result"), item.result},
            {QStringLiteral("metric"), item.metric},
            {QStringLiteral("testedAtUtc"), item.testedAtUtc}
        });
    }
    return rows;
}

void ApplicationController::runServerProbe(const QString& profileId, const QString& serverId, bool speedTest, std::function<void()> completion, CoreType preferredCore) {
    const bool quiet = static_cast<bool>(completion);
    const QSettings prefs;
    const QString configuredUrl = prefs.value(speedTest ? QStringLiteral("deck/speedTestUrl")
                                                        : QStringLiteral("deck/realTestUrl"),
        speedTest ? QStringLiteral("https://speed.cloudflare.com/__down?bytes=5000000")
                  : QStringLiteral("https://cp.cloudflare.com/generate_204")).toString().trimmed();
    const QUrl configuredTarget(configuredUrl);
    if (!configuredTarget.isValid() || configuredTarget.host().isEmpty()
        || (configuredTarget.scheme() != QStringLiteral("http") && configuredTarget.scheme() != QStringLiteral("https"))) {
        if (!quiet) emit operationCompleted(false, QStringLiteral("Configured test URL must be a valid HTTP or HTTPS URL."));
        if (completion) completion();
        return;
    }
    const QUuid profileUuid(profileId);
    const auto servers = profileRepository_->servers(profileUuid);
    if (!profileRepository_->lastError().isEmpty()) {
        if (!quiet) emit operationCompleted(false, profileRepository_->lastError());
        if (completion) completion();
        return;
    }
    const auto found = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& item) { return item.id.toString(QUuid::WithoutBraces) == serverId; });
    if (found == servers.cend()) {
        if (!quiet) emit operationCompleted(false, QStringLiteral("Server not found"));
        if (completion) completion();
        return;
    }
    const Server server = *found;
    const ServerMaterializer materializeInstanceSocks = [this](Server& hop, QString* error) {
        QJsonParseError parseError;
        const QJsonDocument settings = QJsonDocument::fromJson(
            hop.settingsJson.trimmed().isEmpty() ? QByteArrayLiteral("{}") : hop.settingsJson.toUtf8(),
            &parseError);
        if (parseError.error != QJsonParseError::NoError || !settings.isObject()) {
            if (error) *error = QStringLiteral("SOCKS server settings are invalid JSON.");
            return false;
        }
        const QString reference = settings.object().value(QStringLiteral("coreDeckInstanceId")).toString().trimmed();
        if (reference.isEmpty()) return true;
        const QUuid upstreamId(reference);
        const auto upstream = findManagedInstance(upstreamId);
        const Instance* registered = instanceRegistry_->find(upstreamId);
        if (!upstream || !registered || registered->state != InstanceState::Running
            || (upstream->coreType == CoreType::Tor && torBootstrapPercent_.value(upstreamId, 0) < 100)) {
            if (error) *error = QStringLiteral("Referenced CoreDeck SOCKS Instance is not running and ready.");
            return false;
        }
        hop.protocol = QStringLiteral("socks");
        hop.address = QStringLiteral("127.0.0.1");
        hop.port = upstream->socksPort;
        return true;
    };
    const ChainServerResolution resolution = resolveChainServers(servers, server, materializeInstanceSocks);
    if (!resolution.ok()) {
        if (!quiet) emit operationCompleted(false, QStringLiteral("Unable to resolve server for testing: %1").arg(resolution.error));
        if (completion) completion();
        return;
    }
    const QList<Server> chain = resolution.servers;
    const auto xraySupports = [](const QString& protocol) {
        const QString normalized = protocol.trimmed().toLower();
        return normalized == QStringLiteral("vless") || normalized == QStringLiteral("vmess")
            || normalized == QStringLiteral("trojan") || normalized == QStringLiteral("shadowsocks")
            || normalized == QStringLiteral("socks") || normalized == QStringLiteral("http");
    };
    const bool requiresSingBox = std::any_of(chain.cbegin(), chain.cend(),
        [&](const Server& hop) { return !xraySupports(hop.protocol); });
    if (preferredCore == CoreType::Xray && requiresSingBox) {
        if (!quiet) emit operationCompleted(false, QStringLiteral("This server or Chain contains a protocol unsupported by the selected Xray Instance."));
        if (completion) completion();
        return;
    }
    Instance testInstance;
    testInstance.id = QUuid::createUuid();
    testInstance.name = QStringLiteral("Server test · %1").arg(server.name);
    testInstance.profileId = profileUuid;
    testInstance.coreType = (preferredCore == CoreType::Xray || preferredCore == CoreType::SingBox)
        ? preferredCore : (requiresSingBox ? CoreType::SingBox : CoreType::Xray);
    PortAllocator allocator;
    const auto testPorts = allocator.findAvailable(allManagedInstances());
    if (!testPorts.has_value()) {
        if (!quiet) emit operationCompleted(false, QStringLiteral("Unable to allocate temporary proxy ports"));
        if (completion) completion();
        return;
    }
    testInstance.socksPort = testPorts->socks;
    testInstance.httpPort = testPorts->http;

    QString executable;
    QStringList arguments;
    const auto tempDir = QSharedPointer<QTemporaryDir>::create();
    if (!tempDir->isValid()) {
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        if (!quiet) emit operationCompleted(false, QStringLiteral("Unable to create a temporary config directory"));
        if (completion) completion();
        return;
    }

    QString configJson;
    if (testInstance.coreType == CoreType::SingBox) {
        const SingBoxConfigBuilder builder;
        const auto result = builder.build(testInstance, chain);
        if (!result.ok) {
            PortAllocator::release(testInstance.socksPort);
            PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
            if (!quiet) emit operationCompleted(false, QStringLiteral("Sing-box config error: %1").arg(result.error));
            if (completion) completion();
            return;
        }
        configJson = QString::fromUtf8(result.document.toJson(QJsonDocument::Compact));
        static SingBoxAdapter adapter;
        executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
        arguments = adapter.argumentsForConfig(tempDir->filePath(QStringLiteral("config.json")));
    } else {
        const XrayConfigBuilder builder;
        const auto result = builder.build(testInstance, chain);
        if (!result.ok) {
            PortAllocator::release(testInstance.socksPort);
            PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
            if (!quiet) emit operationCompleted(false, QStringLiteral("Xray config error: %1").arg(result.error));
            if (completion) completion();
            return;
        }
        configJson = QString::fromUtf8(result.document.toJson(QJsonDocument::Compact));
        static XrayAdapter adapter;
        executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
        arguments = adapter.argumentsForConfig(tempDir->filePath(QStringLiteral("config.json")));
    }

    if (executable.isEmpty() || !QFileInfo(executable).isFile() || !QFileInfo(executable).isExecutable()) {
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        if (!quiet) emit operationCompleted(false, QStringLiteral("Required core executable is missing or not executable"));
        if (completion) completion();
        return;
    }

    const QString testConfigPath = tempDir->filePath(QStringLiteral("config.json"));
    QFile configFile(testConfigPath);
    const QByteArray configBytes = configJson.toUtf8();
    if (!configFile.open(QIODevice::WriteOnly | QIODevice::Text) ||
        configFile.write(configBytes) != configBytes.size() || !configFile.flush()) {
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        if (!quiet) emit operationCompleted(false, QStringLiteral("Unable to write temporary core config: %1").arg(configFile.errorString()));
        if (completion) completion();
        return;
    }
    configFile.close();
    if (!QFile::setPermissions(testConfigPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        if (!quiet) emit operationCompleted(false, QStringLiteral("Unable to secure temporary test configuration permissions."));
        if (completion) completion();
        return;
    }

    const CoreValidationResult nativeValidation = CoreValidationRunner::validateFile(
        testInstance.coreType, executable, testConfigPath, tempDir->path());
    if (!nativeValidation.valid) {
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        if (!quiet) emit operationCompleted(false, QStringLiteral("Core rejected the test configuration: %1").arg(nativeValidation.error));
        if (completion) completion();
        return;
    }

    auto* network = new QNetworkAccessManager(this);
    network->setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), testInstance.socksPort));
    const auto cleanupState = QSharedPointer<bool>::create(false);
    const auto requestState = QSharedPointer<bool>::create(false);
    const auto saveResult = [this, server, speedTest, quiet](bool success, const QString& result, qint64 elapsedMs, qint64 bytes) {
        QString storedResult = result;
        double metric = success ? static_cast<double>(elapsedMs) : -1.0;
        QString mode = QStringLiteral("real");
        if (speedTest) {
            mode = QStringLiteral("speed");
            metric = success && elapsedMs > 0
                ? (static_cast<double>(bytes) * 8.0) / (static_cast<double>(elapsedMs) * 1000.0) : -1.0;
            storedResult = success
                ? QStringLiteral("%1 Mbps · %2 MB").arg(metric, 0, 'f', 2).arg(bytes / (1024.0 * 1024.0), 0, 'f', 2)
                : result;
        }
        profileRepository_->saveServerTestResult(server.id, mode, success, storedResult, metric);
        emitUiDataChanged();
        if (!quiet) emit operationCompleted(success, storedResult);
    };
    const auto finalize = [this, testInstance, tempDir, network, completion]() {
        coreProcessManager_->remove(testInstance.id);
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        if (network) network->deleteLater();
        if (completion) completion();
    };
    const auto cleanup = [this, testInstance, finalize, cleanupState]() {
        if (*cleanupState) return;
        *cleanupState = true;
        CoreProcess* process = coreProcessManager_->find(testInstance.id);
        if (!process || !process->isRunning()) {
            finalize();
            return;
        }
        connect(process, &CoreProcess::finished, this,
            [finalize](int, QProcess::ExitStatus) { finalize(); }, Qt::SingleShotConnection);
        coreProcessManager_->stop(testInstance.id, 1000);
    };
    const auto beginConnectivityCheck = [this, network, testInstance, serverId, saveResult, cleanup, requestState, cleanupState, speedTest, configuredUrl]() {
        if (*requestState || *cleanupState) return;
        *requestState = true;
        QTimer::singleShot(450, this, [network, serverId, saveResult, cleanup, cleanupState, speedTest, configuredUrl]() {
            if (*cleanupState) return;
            QNetworkRequest request{QUrl(configuredUrl)};
            request.setTransferTimeout(speedTest ? 20000 : 12000);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
            auto* timer = new QElapsedTimer;
            timer->start();
            QNetworkReply* reply = network->get(request);
            QObject::connect(reply, &QNetworkReply::finished, reply,
                [reply, timer, saveResult, cleanup, cleanupState, speedTest]() {
                    const qint64 elapsed = timer->elapsed();
                    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                    const QByteArray payload = reply->readAll();
                    const qint64 bytes = payload.size();
                    if (*cleanupState) {
                        reply->deleteLater();
                        delete timer;
                        return;
                    }
                    const bool success = reply->error() == QNetworkReply::NoError
                        && status >= 200 && status < 400 && (!speedTest || bytes > 0);
                    const QString result = success
                        ? (speedTest
                            ? QStringLiteral("Speed test downloaded %1 MB in %2 ms").arg(bytes / (1024.0 * 1024.0), 0, 'f', 2).arg(elapsed)
                            : QStringLiteral("Connected through SOCKS5 in %1 ms (HTTP %2)").arg(elapsed).arg(status))
                        : QStringLiteral("Proxy request failed: %1").arg(reply->errorString());
                    saveResult(success, result, elapsed, bytes);
                    reply->deleteLater();
                    delete timer;
                    cleanup();
                });
        });
    };

    CoreProcess* process = coreProcessManager_->start(testInstance.id, executable, arguments, tempDir->path());
    if (!process) {
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        network->deleteLater();
        if (!quiet) emit operationCompleted(false, QStringLiteral("Unable to start temporary core process"));
        if (completion) completion();
        return;
    }
    QObject::connect(process, &CoreProcess::stateChanged, this,
        [saveResult, cleanup, beginConnectivityCheck, cleanupState, speedTest](InstanceState state) {
            if (state == InstanceState::Running) {
                beginConnectivityCheck();
            } else if (state == InstanceState::Failed || state == InstanceState::Stopped) {
                if (!*cleanupState) {
                    saveResult(false, speedTest ? QStringLiteral("Speed test failed: core process stopped") : QStringLiteral("Core process stopped before a proxied connection could be tested"), -1, 0);
                    cleanup();
                }
            }
        });
    if (process->state() == InstanceState::Running) {
        beginConnectivityCheck();
    } else if (process->state() == InstanceState::Failed) {
        saveResult(false, speedTest ? QStringLiteral("Speed test failed: core process could not start")
                                    : QStringLiteral("Core process could not start"), -1, 0);
        cleanup();
    }
}

void ApplicationController::testServerTunnelFromUi(const QString& profileId, const QString& serverId) {
    testServerTunnel(profileId, serverId);
}

void ApplicationController::testAllServerLatencies(const QString& profileId) {
    if (latencyBatchActive_) return;
    latencyQueue_.clear();
    latencyTargets_.clear();
    const auto servers = profileRepository_->servers(QUuid(profileId));
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    for (const auto& server : servers) {
        if (!server.enabled || server.protocol == QStringLiteral("chain") || server.protocol == QStringLiteral("hysteria2")
            || server.protocol == QStringLiteral("tuic") || server.protocol == QStringLiteral("wireguard")) continue;
        latencyTargets_.insert(server.id, server);
        latencyQueue_.enqueue({profileId, server.id.toString(QUuid::WithoutBraces)});
    }
    latencyTotal_ = latencyQueue_.size();
    latencyCompleted_ = 0;
    latencyBatchActive_ = latencyTotal_ > 0;
    emitUiDataChanged();
    processLatencyQueue();
}

void ApplicationController::testAllServerTunnels(const QString& profileId) {
    tunnelTestQueue_.clear();
    const auto servers = profileRepository_->servers(QUuid(profileId));
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    for (const auto& server : servers) {
        if (server.enabled && server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0)
            tunnelTestQueue_.enqueue(qMakePair(profileId, server.id.toString(QUuid::WithoutBraces)));
        else if (server.enabled)
            tunnelTestQueue_.enqueue(qMakePair(profileId, server.id.toString(QUuid::WithoutBraces)));
    }
    tunnelBatchActive_ = true;
    emit operationCompleted(true, QStringLiteral("Queued %1 sequential tunnel tests").arg(tunnelTestQueue_.size()));
    processNextTunnelTest();
}

void ApplicationController::processNextTunnelTest() {
    if (!tunnelBatchActive_) return;
    if (tunnelTestQueue_.isEmpty()) {
        tunnelBatchActive_ = false;
        emit operationCompleted(true, QStringLiteral("All tunnel tests completed"));
        return;
    }
    const auto next = tunnelTestQueue_.dequeue();
    runServerProbe(next.first, next.second, false, [this]() {
        QTimer::singleShot(0, this, &ApplicationController::processNextTunnelTest);
    });
}



// Subscription Management

void ApplicationController::addSubscription(const QString& profileId) {
    Subscription sub;
    sub.id = QUuid::createUuid();
    sub.profileId = QUuid(profileId);
    sub.name = "Subscription";
    sub.url = "";
    sub.enabled = true;
    sub.lastUpdatedUtc = "";
    sub.updateIntervalMinutes = 60; // 1 hour

    if (profileRepository_->saveSubscription(sub)) {
        emit operationCompleted(true, "Subscription added");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to add subscription");
    }
}


void ApplicationController::removeSubscription(const QString& profileId, const QString& subscriptionId) {
    QUuid subUuid(subscriptionId);
    if (profileRepository_->removeSubscription(subUuid)) {
        emit operationCompleted(true, "Subscription removed");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to remove subscription");
    }
}

void ApplicationController::refreshSubscription(const QString& profileId, const QString& subscriptionId) {
    QUuid profileUuid(profileId);
    QUuid subUuid(subscriptionId);
    auto subs = profileRepository_->subscriptions(profileUuid);
    Subscription sub;
    for (const auto& s : subs) {
        if (s.id == subUuid) {
            sub = s;
            break;
        }
    }
    if (sub.id.isNull()) {
        emit operationCompleted(false, "Subscription not found");
        return;
    }

    // Fetch and parse subscription
    const QUrl subscriptionUrl{sub.url};
    // Stored through FileReader (which prefixes every Settings key with "deck/").
    const bool allowInsecureHttp = settings_
        ? settings_->value(QStringLiteral("deck/subscriptions/allowInsecureHttp"), false).toBool() : false;
    const QString urlError = validateSubscriptionUrl(subscriptionUrl, allowInsecureHttp);
    if (!urlError.isEmpty()) {
        emit operationCompleted(false, "Subscription refresh failed: " + urlError);
        return;
    }
    QNetworkAccessManager* manager = new QNetworkAccessManager(this);
    QNetworkRequest request{subscriptionUrl};
    request.setHeader(QNetworkRequest::UserAgentHeader, "CoreDeck/1.0");
    // A slow or hostile server must not hang the refresh or exhaust memory,
    // and a redirect must not downgrade https to http.
    request.setTransferTimeout(kSubscriptionTransferTimeoutMs);
    // Never let QNetworkAccessManager follow an unchecked redirect target.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setMaximumRedirectsAllowed(kSubscriptionMaxRedirects);

    QNetworkReply* reply = manager->get(request);
    auto tooLarge = std::make_shared<bool>(false);
    connect(reply, &QNetworkReply::downloadProgress, this, [reply, tooLarge](qint64 received, qint64 total) {
        if (received > kSubscriptionMaxBytes || total > kSubscriptionMaxBytes) {
            *tooLarge = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, manager, profileId, subscriptionId, sub, tooLarge, allowInsecureHttp]() mutable {
        reply->deleteLater();
        manager->deleteLater();

        if (*tooLarge) {
            emit operationCompleted(false, "Subscription refresh failed: the response is larger than 8 MiB.");
            return;
        }
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus >= 300 && httpStatus < 400) {
            const QUrl redirectTarget = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
            const QString redirectError = validateSubscriptionRedirectTarget(reply->url(), redirectTarget, allowInsecureHttp);
            emit operationCompleted(false, redirectError.isEmpty()
                ? QStringLiteral("Subscription refresh failed: redirects are disabled for security. Update the URL to the final destination.")
                : QStringLiteral("Subscription refresh failed: %1").arg(redirectError));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            emit operationCompleted(false, "Subscription refresh failed: " + reply->errorString());
            return;
        }

        QByteArray data = reply->readAll();
        QString decoded = SubscriptionPayloadDecoder::decode(data);
        if (decoded.isEmpty()) {
            emit operationCompleted(false, "Failed to decode subscription payload");
            return;
        }

        // Parse share links from decoded payload
        ::coredeck::ShareLinkParser parser;
        auto results = parser.parseMany(decoded, QUuid(profileId));
        
        QList<Server> servers;
        for (const auto& result : results) {
            if (result.server.has_value()) {
                servers.append(result.server.value());
            }
        }

        // Update subscription servers
        QUuid subUuid(subscriptionId);
        if (profileRepository_->replaceSubscriptionServers(subUuid, QUuid(profileId), servers)) {
            profileRepository_->markSubscriptionUpdated(subUuid, QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
            emit operationCompleted(true, QString("Refreshed: %1 servers").arg(servers.size()));
            emitUiDataChanged();
        } else {
            emit operationCompleted(false, "Failed to update subscription servers");
        }
    });
}

void ApplicationController::refreshAllSubscriptions(const QString& profileId) {
    QUuid profileUuid(profileId);
    auto subscriptions = profileRepository_->subscriptions(profileUuid);
    for (const auto& sub : subscriptions) {
        if (sub.enabled) {
            refreshSubscription(profileId, sub.id.toString(QUuid::WithoutBraces));
        }
    }
}

void ApplicationController::checkSubscriptionAutoRefresh() {
    auto profiles = profileRepository_->profiles();
    for (const auto& profile : profiles) {
        auto subscriptions = profileRepository_->subscriptions(profile.id);
        for (const auto& sub : subscriptions) {
            if (!sub.enabled || sub.updateIntervalMinutes <= 0) continue;
            
            QDateTime lastUpdated;
            if (!sub.lastUpdatedUtc.isEmpty()) {
                lastUpdated = QDateTime::fromString(sub.lastUpdatedUtc, Qt::ISODate);
            }
            
            if (lastUpdated.isNull() || lastUpdated.addSecs(sub.updateIntervalMinutes * 60) <= QDateTime::currentDateTimeUtc()) {
                refreshSubscription(profile.id.toString(QUuid::WithoutBraces), sub.id.toString(QUuid::WithoutBraces));
            }
        }
    }
}

void ApplicationController::refreshProcessStats() {
    auto instances = instanceRepository_->all();
    for (const auto& instance : instances) {
        CoreProcess* process = coreProcessManager_->find(instance.id);
        if (process && process->isRunning()) {
            qint64 pid = process->processId();
            if (pid > 0) {
                auto stats = getProcessStats(pid);
                if (stats.valid) {
                    instanceCpuPercent_[instance.id] = stats.cpuPercent;
                    instanceMemoryBytes_[instance.id] = stats.memoryBytes;
                }
            }
        } else {
            // Instance not running, clear stats
            instanceCpuPercent_.remove(instance.id);
            instanceMemoryBytes_.remove(instance.id);
        }
    }
    emitUiDataChanged();
}

void ApplicationController::toggleSubscriptionEnabled(const QString& profileId, const QString& subscriptionId, bool enabled) {
    QUuid profileUuid(profileId);
    auto subs = profileRepository_->subscriptions(profileUuid);
    Subscription sub;
    for (const auto& s : subs) {
        if (s.id.toString(QUuid::WithoutBraces) == subscriptionId) {
            sub = s;
            break;
        }
    }
    if (sub.id.isNull()) return;

    sub.enabled = enabled;
    if (profileRepository_->saveSubscription(sub)) {
        emitUiDataChanged();
    }
}


// Chain Builder




// Backup/Restore


// Core Management

// Logs

// Settings

// Traffic/Statistics

// Utility

QString ApplicationController::getVersion() const {
    return QCoreApplication::applicationVersion();
}

QString ApplicationController::qtRuntimeVersion() const {
    return QString::fromLatin1(qVersion());
}

void ApplicationController::openExternalUrl(const QString& url) {
    QDesktopServices::openUrl(QUrl(url));
}

// Private slots

void ApplicationController::onCoreProcessStateChanged(const QUuid& instanceId, InstanceState state) {
    if (!instanceRegistry_->find(instanceId)) {
        if (const auto stored = findManagedInstance(instanceId)) instanceRegistry_->add(*stored);
    }
    if (const Instance* registered = instanceRegistry_->find(instanceId)) {
        Instance updated = *registered;
        updated.state = state;
        instanceRegistry_->update(updated);
    }
    emit instanceStateChanged(instanceId, static_cast<int>(state));
    emitUiDataChanged();

    if (state == InstanceState::Running) {
        fetchInstanceStats(instanceId);
    }
}

static QString redactSensitiveLogText(QString message)
{
    static const QRegularExpression keyValue(
        QStringLiteral("(?i)([\\\"']?(?:password|private[ _-]?key|client_private_key|pre[ _-]?shared[ _-]?key|presharedkey|psk|token|access_token|accesstoken|refresh_token|refreshtoken|fcm_token|fcmtoken|authorization|client_secret|clientsecret|secret|api_key|apikey|header_protection_key|headerprotectionkey|warp_token|warptoken|license[ _-]?key|license)[\\\"']?\\s*[:=]\\s*)(?:\\\"[^\\\"]*\\\"|'[^']*'|[^\\s,;}]+)"));
    static const QRegularExpression bearer(
        QStringLiteral("(?i)(authorization\\s*:\\s*bearer\\s+)[A-Za-z0-9._~+/-]+=*"));
    static const QRegularExpression urlCredentials(
        QStringLiteral("(://[^:/@\\s]+:)[^@\\s]+@"));
    static const QRegularExpression querySecret(
        QStringLiteral("(?i)([?&](?:token|key|password|secret|auth|license)=)[^&\\s]+"));
    message.replace(keyValue, QStringLiteral("\\1<redacted>"));
    message.replace(bearer, QStringLiteral("\\1<redacted>"));
    message.replace(urlCredentials, QStringLiteral("\\1<redacted>@"));
    message.replace(querySecret, QStringLiteral("\\1<redacted>"));
    return message;
}

static void appendCoreLog(const QUuid& instanceId, const QString& message, bool torService = false) {
    const QString base = torService ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(instanceId);
    const QString dir = base + QStringLiteral("/logs");
    if (!QDir().mkpath(dir) ||
        !QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner))
        return;
    QFile file(dir + QStringLiteral("/core.log"));
    if (file.size() > 2 * 1024 * 1024) file.remove();
    if (file.open(QIODevice::WriteOnly | QIODevice::Append)) {
        if (!QFile::setPermissions(file.fileName(), QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
            file.close();
            return;
        }
        const QString safeMessage = redactSensitiveLogText(message);
        const QByteArray safeBytes = safeMessage.endsWith('\n') ? safeMessage.toUtf8() : safeMessage.toUtf8() + '\n';
        file.write(safeBytes);
    }
}

void ApplicationController::onCoreProcessLog(const QUuid& instanceId, const QString& rawMessage) {
    QString message = rawMessage;
    const auto instance = findManagedInstance(instanceId);
    if (instance && instance->coreType == CoreType::Tor) {
        static const QRegularExpression bridgeLine(QStringLiteral("\\bBridge\\s+.*"), QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression fingerprint(QStringLiteral("\\b[A-Fa-f0-9]{40}\\b"));
        static const QRegularExpression sensitiveBridgeField(QStringLiteral("\\b(cert|pubkey|url|front|fronts)=([^\\s]+)"), QRegularExpression::CaseInsensitiveOption);
        message.replace(bridgeLine, QStringLiteral("Bridge <redacted>"));
        message.replace(fingerprint, QStringLiteral("<fingerprint>"));
        message.replace(sensitiveBridgeField, QStringLiteral("\\1=<redacted>"));
    }
    appendCoreLog(instanceId, message, instance && instance->coreType == CoreType::Tor);
    if (instance && instance->coreType == CoreType::Tor) {
        static const QRegularExpression bootstrapPattern(QStringLiteral("Bootstrapped\\s+(\\d+)%"));
        const auto match = bootstrapPattern.match(message);
        if (match.hasMatch()) {
            const int observedPercent = qBound(0, match.captured(1).toInt(), 100);
            if (observedPercent >= 100) {
                // A Tor bootstrap log is not enough: verify a real request through
                // the configured SOCKS listener and require IsTor=true before 100%.
                torBootstrapPercent_[instanceId] = 99;
                if (!torSocksVerificationRequestByInstance_.contains(instanceId)
                    && !torSocksVerificationScheduled_.contains(instanceId))
                    verifyTorSocksRoute(instanceId);
            } else {
                torBootstrapPercent_[instanceId] = observedPercent;
            }
            emit torBootstrapChanged(instanceId, torBootstrapPercent_[instanceId]);
            emitUiDataChanged();
        }
    }
    emit logMessage(QString("[%1] %2").arg(instanceId.toString(QUuid::WithoutBraces).left(8), message), 0);
}

void ApplicationController::verifyTorSocksRoute(const QUuid& instanceId) {
    if (torSocksVerificationRequestByInstance_.contains(instanceId)
        || torSocksVerificationScheduled_.contains(instanceId)) return;
    const auto instance = findManagedInstance(instanceId);
    const CoreProcess* process = coreProcessManager_ ? coreProcessManager_->find(instanceId) : nullptr;
    if (!instance || !process || !process->isRunning()) return;
    const int attempt = torSocksVerificationAttempts_.value(instanceId, 0) + 1;
    if (attempt > 3) return;
    torSocksVerificationAttempts_.insert(instanceId, attempt);
    if (nextTorSocksVerificationRequestId_ >= 0) nextTorSocksVerificationRequestId_ = -1;
    const int requestId = nextTorSocksVerificationRequestId_--;
    torSocksVerificationRequests_.insert(requestId, instanceId);
    torSocksVerificationRequestByInstance_.insert(instanceId, requestId);
    appendCoreLog(instanceId, QStringLiteral("Tor reached bootstrap 100%; verifying the local SOCKS route and Tor exit identity (attempt %1/3).").arg(attempt), true);
    fetchThroughInstance(requestId, instanceId.toString(QUuid::WithoutBraces),
        QStringLiteral("https://check.torproject.org/api/ip"), QStringLiteral("{}"));
}

void ApplicationController::onTorSocksVerificationFinished(int requestId, bool ok, int status, const QString& body) {
    const auto request = torSocksVerificationRequests_.find(requestId);
    if (request == torSocksVerificationRequests_.end()) return;
    const QUuid instanceId = request.value();
    torSocksVerificationRequests_.erase(request);
    torSocksVerificationRequestByInstance_.remove(instanceId);
    const CoreProcess* process = coreProcessManager_ ? coreProcessManager_->find(instanceId) : nullptr;
    if (!process || !process->isRunning()) return;

    TorExitCheckResult result;
    if (ok && status >= 200 && status < 300)
        result = TorExitCheck::parseResponse(body.toUtf8());
    else
        result.error = body.trimmed().isEmpty()
            ? QStringLiteral("SOCKS exit check failed with HTTP/network status %1.").arg(status)
            : body.left(500);

    if (result.verified) {
        torSocksVerificationAttempts_.remove(instanceId);
        torSocksVerificationScheduled_.remove(instanceId);
        torVerifiedExitIps_.insert(instanceId, result.exitIp);
        torBootstrapPercent_[instanceId] = 100;
        appendCoreLog(instanceId, QStringLiteral("Tor SOCKS route verified. Tor exit IP: %1").arg(result.exitIp), true);
        emit torBootstrapChanged(instanceId, 100);
        if (torSmartConnectCandidates_.contains(instanceId)) {
            torSmartConnectCandidates_.remove(instanceId);
            torSmartConnectIndex_.remove(instanceId);
            torSmartConnectGeneration_.remove(instanceId);
            torSmartConnectRestartPending_.remove(instanceId);
            emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), true,
                QStringLiteral("Tor bootstrapped and the SOCKS exit route was verified."));
        }
        emitUiDataChanged();
        return;
    }

    const int attempts = torSocksVerificationAttempts_.value(instanceId, 0);
    if (attempts < 3) {
        torSocksVerificationScheduled_.insert(instanceId);
        QTimer::singleShot(5000, this, [this, instanceId] {
            torSocksVerificationScheduled_.remove(instanceId);
            verifyTorSocksRoute(instanceId);
        });
    } else {
        appendCoreLog(instanceId, QStringLiteral("Tor reached bootstrap 100%, but SOCKS verification failed; CoreDeck will not report Connected: %1").arg(result.error), true);
        emit logMessage(QStringLiteral("Tor SOCKS verification failed: %1").arg(result.error), 1);
    }
    emitUiDataChanged();
}

void ApplicationController::onCoreProcessError(const QUuid& instanceId, const QString& error) {
    const auto instance = findManagedInstance(instanceId);
    appendCoreLog(instanceId, QStringLiteral("error: ") + error, instance && instance->coreType == CoreType::Tor);
    emit logMessage(QString("Core error [%1]: %2").arg(instanceId.toString(QUuid::WithoutBraces).left(8), error), 2);
    if (!stopDependentInstances(instanceId)) {
        appendCoreLog(instanceId, QStringLiteral("Dependency graph could not be resolved after a Core failure; stopping every other managed process to prevent stale upstream routes."),
            instance && instance->coreType == CoreType::Tor);
        for (const Instance& candidate : allManagedInstances())
            if (candidate.id != instanceId) stopInstanceCore(candidate.id, false);
    }
    if (torSmartConnectCandidates_.contains(instanceId))
        return; // Smart Connect advances to the next candidate after process exit.

    // Crash recovery
    int attempts = crashRestartAttempts_.value(instanceId, 0);
    if (attempts < 3) {
        crashRestartAttempts_[instanceId] = attempts + 1;
        QTimer::singleShot(5000 * (attempts + 1), this, [this, instanceId]() {
            startInstanceCore(instanceId);
        });
    }
}

void ApplicationController::onCoreProcessFinished(const QUuid& instanceId, int exitCode, QProcess::ExitStatus exitStatus) {
    Q_UNUSED(exitCode);
    Q_UNUSED(exitStatus);
    if (!stopDependentInstances(instanceId)) {
        appendCoreLog(instanceId, QStringLiteral("Dependency graph could not be resolved after a Core exit; stopping every other managed process to prevent stale upstream routes."),
            findManagedInstance(instanceId).has_value() &&
                findManagedInstance(instanceId)->coreType == CoreType::Tor);
        for (const Instance& candidate : allManagedInstances())
            if (candidate.id != instanceId) stopInstanceCore(candidate.id, false);
    }
    if (const auto finishedInstance = findManagedInstance(instanceId);
        finishedInstance && finishedInstance->coreType == CoreType::Tor) {
        QStringList transportPaths;
        const QVariantMap transportStatus = getCoreStatus().value(QStringLiteral("torTransports")).toMap();
        for (const QVariant& value : transportStatus)
            if (!value.toString().isEmpty()) transportPaths.append(value.toString());
        const QStringList originalPaths = transportPaths;
        for (const QString& path : originalPaths) {
            const QString token = TorConfigBuilder::transportExecutablePathToken(path);
            if (!token.isEmpty()) transportPaths.append(token);
        }
        transportPaths.removeDuplicates();
        for (const QString& stopped : TorProcessCleanup::terminateMatchingExecutables(transportPaths))
            appendCoreLog(instanceId, QStringLiteral("Stopped leftover Tor transport: %1").arg(stopped), true);
    }
    instanceConfigDirectories_.remove(instanceId);
    torBootstrapPercent_.remove(instanceId);
    torVerifiedExitIps_.remove(instanceId);
    torSocksVerificationScheduled_.remove(instanceId);
    torSocksVerificationAttempts_.remove(instanceId);
    torSocksVerificationRequestByInstance_.remove(instanceId);
    for (auto it = torSocksVerificationRequests_.begin(); it != torSocksVerificationRequests_.end();) {
        if (it.value() == instanceId) it = torSocksVerificationRequests_.erase(it);
        else ++it;
    }
    if (torSmartConnectRestartPending_.remove(instanceId)) {
        QTimer::singleShot(300, this, [this, instanceId] {
            if (!torSmartConnectCandidates_.contains(instanceId)) return;
            startInstanceCore(instanceId);
            if (!coreProcessManager_->find(instanceId)) {
                torSmartConnectCandidates_.remove(instanceId);
                torSmartConnectIndex_.remove(instanceId);
                emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), false,
                    QStringLiteral("Tor could not start with the next bridge configuration."));
                return;
            }
            armTorSmartConnectAttempt(instanceId);
        });
    } else if (torSmartConnectCandidates_.contains(instanceId)) {
        QTimer::singleShot(300, this, [this, instanceId] { advanceTorSmartConnect(instanceId); });
    }
    if (torControlClients_.contains(instanceId)) {
        torControlClients_.value(instanceId)->cancel();
        torControlClients_.value(instanceId)->deleteLater();
        torControlClients_.remove(instanceId);
    }
    emitUiDataChanged();
}

// Private methods

std::optional<Instance> ApplicationController::findManagedInstance(const QUuid& instanceId) const {
    const Instance warp = warpRuntimeAdapter();
    if (!warp.id.isNull() && warp.id == instanceId) return warp;
    if (torServiceRepository_) {
        const auto service = torServiceRepository_->load();
        if (service && service->id == instanceId) return torRuntimeAdapter(*service);
    }
    return instanceRepository_ ? instanceRepository_->find(instanceId) : std::nullopt;
}

QList<Instance> ApplicationController::allManagedInstances() const {
    QList<Instance> result = instanceRepository_ ? instanceRepository_->all() : QList<Instance>{};
    const Instance warp = warpRuntimeAdapter();
    if (!warp.id.isNull()) result.append(warp);
    if (torServiceRepository_) {
        const auto service = torServiceRepository_->load();
        if (service) result.append(torRuntimeAdapter(*service));
    }
    return result;
}

bool ApplicationController::saveManagedInstance(const Instance& instance) {
    if (instance.coreType == CoreType::Tor) {
        TorService service;
        service.id = instance.id;
        service.socksPort = instance.socksPort;
        service.httpPort = instance.httpPort;
        service.autoStart = instance.autoStart;
        service.optionsJson = instance.optionsJson;
        if (!torServiceRepository_ || !torServiceRepository_->save(service)) {
            emit operationCompleted(false, QStringLiteral("Unable to save Tor service: %1")
                .arg(torServiceRepository_ ? torServiceRepository_->lastError() : QStringLiteral("repository unavailable")));
            return false;
        }
        emitUiDataChanged();
        return true;
    }
    return instanceRepository_ && instanceRepository_->save(instance);
}

bool ApplicationController::migrateLegacyTorInstances() {
    if (!instanceRepository_ || !torServiceRepository_ || !profileRepository_) return false;
    const QList<Instance> stored = instanceRepository_->all();
    QList<Instance> legacyTor;
    for (const Instance& instance : stored)
        if (instance.coreType == CoreType::Tor) legacyTor.append(instance);

    auto service = torServiceRepository_->load();
    if (!service && !legacyTor.isEmpty()) {
        const Instance& legacy = legacyTor.first();
        TorService migrated;
        migrated.id = legacy.id;
        migrated.socksPort = legacy.socksPort;
        migrated.httpPort = legacy.httpPort;
        migrated.autoStart = legacy.autoStart;
        migrated.optionsJson = legacy.optionsJson;
        if (!torServiceRepository_->save(migrated)) return false;
        service = migrated;
    }
    if (!service) return true;

    const QUuid canonicalId = service->id;
    if (!legacyTor.isEmpty()) {
        const QUuid migrationSourceId = legacyTor.first().id;
        const QString oldDirectory = StoragePaths::instanceDirectory(migrationSourceId);
        const QString serviceDirectory = StoragePaths::torServiceDirectory();
        const QString oldData = QDir(oldDirectory).filePath(QStringLiteral("tor-data"));
        const QString newData = QDir(serviceDirectory).filePath(QStringLiteral("tor-data"));
        if (QDir(oldData).exists() && !QDir(newData).exists() && !QDir().rename(oldData, newData)) {
            qCritical() << "Unable to migrate the legacy Tor DataDirectory:" << oldData;
            return false;
        }
        for (const QString& fileName : {QStringLiteral("torrc"), QStringLiteral("control-port")}) {
            const QString source = QDir(oldDirectory).filePath(fileName);
            const QString destination = QDir(serviceDirectory).filePath(fileName);
            if (QFileInfo::exists(source) && !QFileInfo::exists(destination) && !QFile::copy(source, destination)) {
                qCritical() << "Unable to migrate legacy Tor runtime file:" << source;
                return false;
            }
        }
        const QString oldLogs = QDir(oldDirectory).filePath(QStringLiteral("logs"));
        const QString newLogs = QDir(serviceDirectory).filePath(QStringLiteral("logs"));
        if (QDir(oldLogs).exists() && !QDir(newLogs).exists() && !QDir().rename(oldLogs, newLogs)) {
            qCritical() << "Unable to migrate legacy Tor logs:" << oldLogs;
            return false;
        }
    }
    for (const Instance& legacy : legacyTor) {
        if (legacy.id != canonicalId) {
            for (const Profile& profile : profileRepository_->profiles()) {
                const auto profileServers = profileRepository_->servers(profile.id);
                if (!profileRepository_->lastError().isEmpty()) {
                    qWarning() << "Cannot migrate legacy Tor references:" << profileRepository_->lastError();
                    return false;
                }
                for (Server server : profileServers) {
                    QJsonParseError parseError;
                    const QJsonDocument document = QJsonDocument::fromJson(server.settingsJson.toUtf8(), &parseError);
                    if (parseError.error != QJsonParseError::NoError || !document.isObject()) continue;
                    QJsonObject settings = document.object();
                    if (settings.value(QStringLiteral("coreDeckInstanceId")).toString()
                        != legacy.id.toString(QUuid::WithoutBraces)) continue;
                    settings.insert(QStringLiteral("coreDeckInstanceId"), canonicalId.toString(QUuid::WithoutBraces));
                    server.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
                    if (!profileRepository_->saveServer(server)) return false;
                }
            }
        }
        if (!instanceRepository_->remove(legacy.id)) return false;
        const QString legacyDirectory = StoragePaths::instanceDirectory(legacy.id);
        if (legacy.id != canonicalId || !legacyTor.isEmpty())
            QDir(legacyDirectory).removeRecursively();
    }
    return true;
}

bool ApplicationController::validateInstanceConfig(const Instance& instance, QString* error) const {
    if (instance.name.trimmed().isEmpty()) {
        if (error) *error = "Instance name cannot be empty";
        return false;
    }
    if (instance.socksPort <= 0 || instance.socksPort > 65535) {
        if (error) *error = "Invalid SOCKS port";
        return false;
    }
    if (instance.httpPort <= 0 || instance.httpPort > 65535) {
        if (error) *error = "Invalid HTTP port";
        return false;
    }
    if (instance.socksPort == instance.httpPort) {
        if (error) *error = "SOCKS and HTTP ports must be different";
        return false;
    }
    return true;
}

void ApplicationController::applyInstanceProfile(const QUuid& instanceId, const QString& profileId) {
    const auto selected = findManagedInstance(instanceId);
    if (selected && selected->coreType == CoreType::Tor) return;

    auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) return;
    auto instance = instanceOpt.value();

    const QUuid requestedProfileId(profileId);
    if (instance.profileId != requestedProfileId) {
        instance.profileId = requestedProfileId;
        const auto servers = profileRepository_->servers(requestedProfileId);
        if (!profileRepository_->lastError().isEmpty()) {
            emit operationCompleted(false, profileRepository_->lastError());
            return;
        }
        const bool selectedServerExists = std::any_of(servers.cbegin(), servers.cend(),
            [&](const Server& server) { return server.id == instance.serverId; });
        if (!selectedServerExists)
            instance.serverId = QUuid();
        // Hop snapshots are legacy only. The Chain record is authoritative.
        instance.chainServerIds.clear();
    }
    if (!saveManagedInstance(instance))
        emit operationCompleted(false, QStringLiteral("Unable to update Instance profile"));
    else
        emitUiDataChanged();
}

void ApplicationController::startInstanceCore(const QUuid& instanceId) {
    const Instance warp = warpRuntimeAdapter();
    if (!warp.id.isNull() && instanceId == warp.id) {
        startWarpServiceCore();
        return;
    }
    const auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, QStringLiteral("Instance not found"));
        return;
    }
    Instance instance = instanceOpt.value();

    // Resolve every managed Instance SOCKS reference in the selected Profile/Chain.
    // The dependency graph is checked before any process is started, so cycles and
    // missing targets never degrade into a direct connection.
    const QList<Instance> allInstances = allManagedInstances();
    QHash<QUuid, QList<Server>> serversByProfile;
    const auto allServers = profileRepository_->allServers();
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    for (const Server& server : allServers)
        serversByProfile[server.profileId].append(server);
    QHash<QUuid, QList<QUuid>> dependencyMap;
    QHash<QUuid, QString> dependencyErrors;
    for (const Instance& candidate : allInstances) {
        if (candidate.profileId.isNull() || candidate.serverId.isNull()) continue;
        const auto collected = collectServerInstanceDependencies(
            serversByProfile.value(candidate.profileId), candidate);
        if (!collected.error.isEmpty()) dependencyErrors.insert(candidate.id, collected.error);
        else dependencyMap.insert(candidate.id, collected.instanceIds);
    }
    const auto dependencyOrder = resolveInstanceStartOrder(
        allInstances, dependencyMap, instanceId, dependencyErrors);
    if (!dependencyOrder.ok()) {
        emit operationCompleted(false, dependencyOrder.error);
        return;
    }

    for (const QUuid& dependencyId : dependencyOrder.startOrder) {
        const auto dependency = findManagedInstance(dependencyId);
        if (!dependency) {
            emit operationCompleted(false, QStringLiteral("A referenced CoreDeck Instance no longer exists."));
            return;
        }
        if (dependency->coreType == CoreType::External) {
            emit operationCompleted(false, QStringLiteral("A Chain dependency points to an External Instance that CoreDeck cannot start."));
            return;
        }
        const Instance warpService = warpRuntimeAdapter();
        const bool isWarpService = !warpService.id.isNull() && dependency->id == warpService.id;
        if (dependency->coreType != CoreType::Tor && !isWarpService && dependency->rawConfig.trimmed().isEmpty()
            && (dependency->profileId.isNull() || dependency->serverId.isNull())) {
            emit operationCompleted(false, QStringLiteral("Upstream Instance %1 has no selected Profile server or raw config.")
                .arg(dependency->name));
            return;
        }
        const Instance* registeredDependency = instanceRegistry_->find(dependencyId);
        const InstanceState dependencyState = registeredDependency
            ? registeredDependency->state : InstanceState::Stopped;
        const bool torNeedsBootstrap = dependency->coreType == CoreType::Tor
            && torBootstrapPercent_.value(dependencyId, 0) < 100;
        if (dependencyState == InstanceState::Running && !torNeedsBootstrap)
            continue;
        if (dependencyState == InstanceState::Stopping) {
            emit operationCompleted(false, QStringLiteral("Upstream Instance %1 is stopping; start the dependent Instance again after the upstream has stopped.")
                .arg(dependency->name));
            return;
        }

        if (pendingDependencyStarts_.contains(instanceId)) {
            if (pendingDependencyIds_.value(instanceId) == dependencyId)
                return;
            // A previous attempt may have been waiting on a different upstream
            // after the selected Chain changed. Invalidate its callbacks.
            pendingDependencyStarts_.remove(instanceId);
            pendingDependencyIds_.remove(instanceId);
        }
        pendingDependencyStarts_.insert(instanceId);
        pendingDependencyIds_.insert(instanceId, dependencyId);

        connect(this, &ApplicationController::instanceStateChanged, this,
            [this, instanceId, dependencyId](const QUuid& changedId, int stateCode) {
                if (changedId != dependencyId ||
                    pendingDependencyIds_.value(instanceId) != dependencyId)
                    return;
                const auto dependencyInstance = findManagedInstance(dependencyId);
                if (stateCode == static_cast<int>(InstanceState::Failed)
                    || stateCode == static_cast<int>(InstanceState::Stopped)) {
                    pendingDependencyStarts_.remove(instanceId);
                    pendingDependencyIds_.remove(instanceId);
                    emit operationCompleted(false, QStringLiteral("Upstream Instance %1 failed to start; dependent Instance was not started.")
                        .arg(dependencyInstance ? dependencyInstance->name : dependencyId.toString(QUuid::WithoutBraces)));
                    return;
                }
                if (stateCode != static_cast<int>(InstanceState::Running))
                    return;
                if (dependencyInstance && dependencyInstance->coreType == CoreType::Tor
                    && torBootstrapPercent_.value(dependencyId, 0) < 100)
                    return;
                pendingDependencyStarts_.remove(instanceId);
                pendingDependencyIds_.remove(instanceId);
                startInstanceCore(instanceId);
            });
        connect(this, &ApplicationController::torBootstrapChanged, this,
            [this, instanceId, dependencyId](const QUuid& changedId, int percent) {
                if (changedId != dependencyId || percent < 100
                    || pendingDependencyIds_.value(instanceId) != dependencyId)
                    return;
                pendingDependencyStarts_.remove(instanceId);
                pendingDependencyIds_.remove(instanceId);
                startInstanceCore(instanceId);
            });

        if (dependencyState != InstanceState::Starting
            && dependencyState != InstanceState::Running) {
            startInstanceCore(dependencyId);
            const Instance* afterStart = instanceRegistry_->find(dependencyId);
            const InstanceState afterState = afterStart ? afterStart->state : InstanceState::Stopped;
            // A recursive dependency may itself be waiting for another hop.
            // That is a valid pending state; a plain Stopped/Failed state with
            // no nested wait means its preflight failed synchronously.
            if ((afterState == InstanceState::Stopped || afterState == InstanceState::Failed)
                && !pendingDependencyStarts_.contains(dependencyId)) {
                pendingDependencyStarts_.remove(instanceId);
                pendingDependencyIds_.remove(instanceId);
                emit operationCompleted(false, QStringLiteral("Upstream Instance %1 could not enter its start lifecycle; dependent Instance was not started.")
                    .arg(dependency->name));
                return;
            }
        }

        QTimer::singleShot(90000, this, [this, instanceId, dependencyId] {
            if (pendingDependencyIds_.value(instanceId) != dependencyId)
                return;
            pendingDependencyStarts_.remove(instanceId);
            pendingDependencyIds_.remove(instanceId);
            emit operationCompleted(false, QStringLiteral("Timed out waiting for upstream Instance %1. The dependent Instance was not started.")
                .arg(dependencyId.toString(QUuid::WithoutBraces)));
        });
        return;
    }

    const ServerMaterializer materializeInstanceSocks = [this, instanceId](Server& server, QString* error) {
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
        if (targetId.isNull()) {
            if (error) *error = QStringLiteral("The CoreDeck Instance SOCKS reference is invalid.");
            return false;
        }
        if (targetId == instanceId) {
            if (error) *error = QStringLiteral("An Instance cannot use its own SOCKS port as an upstream.");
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

    if (instance.coreType == CoreType::External) {
        emit operationCompleted(false, QStringLiteral("External Instances are not managed by CoreDeck."));
        return;
    }

    if (instance.coreType == CoreType::Tor) {
        QJsonParseError torOptionsError;
        const QJsonDocument torOptionsDocument = QJsonDocument::fromJson(instance.optionsJson.toUtf8(), &torOptionsError);
        if (torOptionsError.error != QJsonParseError::NoError || !torOptionsDocument.isObject()) {
            emit operationCompleted(false, QStringLiteral("Saved Tor service options are invalid JSON."));
            return;
        }
        const QString managedTorExecutable = getManagedCorePath(2);
        const QString torExecutable = managedTorExecutable;
        if (torExecutable.isEmpty() || !QFileInfo::exists(torExecutable) || !QFileInfo(torExecutable).isExecutable()) {
            emit operationCompleted(false, QStringLiteral("Tor executable not found or not executable. Install Tor or set its executable path in Tor settings."));
            return;
        }
        QJsonObject managedTorOptions = torOptionsDocument.object();
        // Never reuse transport executable paths serialized by older CoreDeck
        // versions. Those may point outside the imported, self-contained bundle.
        QJsonObject managedTransportPlugins;
        const QString managedTransportDirectory = QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores/tor/transports"));
        const QDir torBundleDirectory = QFileInfo(torExecutable).absoluteDir();
        const QDir torTransportDirectory = torBundleDirectory.filePath(QStringLiteral("pluggable_transports"));
        const QDir managedTransportDirectoryPath(managedTransportDirectory);
        QString lyrebirdPath = settings_->value(QStringLiteral("cores/torTransportPaths/lyrebird")).toString().trimmed();
        if (lyrebirdPath.isEmpty()) {
            for (const QString& legacy : {QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                                          QStringLiteral("webtunnel"), QStringLiteral("meek_lite")}) {
                lyrebirdPath = settings_->value(QStringLiteral("cores/torTransportPaths/") + legacy).toString().trimmed();
                if (!lyrebirdPath.isEmpty()) break;
            }
        }
        if (!lyrebirdPath.isEmpty() && (!QFileInfo(lyrebirdPath).isFile()
#ifndef Q_OS_WIN
            || !QFileInfo(lyrebirdPath).isExecutable()
#endif
            )) lyrebirdPath.clear();
#ifdef Q_OS_WIN
        const QString lyrebirdName = QStringLiteral("lyrebird.exe");
#else
        const QString lyrebirdName = QStringLiteral("lyrebird");
#endif
        if (lyrebirdPath.isEmpty()) {
            for (const QString& candidate : {torTransportDirectory.filePath(lyrebirdName),
                                             managedTransportDirectoryPath.filePath(lyrebirdName)}) {
                if (QFileInfo(candidate).isExecutable()) { lyrebirdPath = candidate; break; }
            }
        }
        if (!lyrebirdPath.isEmpty()) managedTransportPlugins.insert(QStringLiteral("lyrebird"), lyrebirdPath);
        for (const QString& protocol : {QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                                        QStringLiteral("webtunnel"), QStringLiteral("meek_lite")}) {
            if (!lyrebirdPath.isEmpty()) managedTransportPlugins.insert(protocol, lyrebirdPath);
        }

        for (const QString& protocol : {QStringLiteral("conjure"), QStringLiteral("dnstt")}) {
            QString savedPath = settings_->value(QStringLiteral("cores/torTransportPaths/") + protocol).toString().trimmed();
            if (savedPath.isEmpty()) {
#ifdef Q_OS_WIN
                const QString candidateName = protocol == QStringLiteral("conjure") ? QStringLiteral("conjure-client.exe") : QStringLiteral("dnstt-client.exe");
#else
                const QString candidateName = protocol == QStringLiteral("conjure") ? QStringLiteral("conjure-client") : QStringLiteral("dnstt-client");
#endif
                for (const QString& candidate : {torTransportDirectory.filePath(candidateName),
                                                 managedTransportDirectoryPath.filePath(candidateName)}) {
                    if (QFileInfo(candidate).isExecutable()) { savedPath = candidate; break; }
                }
            }
            if (!savedPath.isEmpty()) managedTransportPlugins.insert(protocol, savedPath);
        }
        managedTorOptions.insert(QStringLiteral("transportPlugins"), managedTransportPlugins);

        QStringList managedExecutablePaths{torExecutable};
        QStringList transportExecutablePaths;
        for (auto it = managedTransportPlugins.begin(); it != managedTransportPlugins.end(); ++it) {
            const QString path = it.value().toString();
            if (!path.isEmpty()) {
                managedExecutablePaths.append(path);
                transportExecutablePaths.append(path);
            }
        }
        for (const QString& path : transportExecutablePaths) {
            const QString token = TorConfigBuilder::transportExecutablePathToken(path);
            if (!token.isEmpty()) managedExecutablePaths.append(token);
        }
        managedExecutablePaths.removeDuplicates();
        for (const QString& stopped : TorProcessCleanup::terminateMatchingExecutables(managedExecutablePaths))
            appendCoreLog(instanceId, QStringLiteral("Stopped stale Tor-managed process: %1").arg(stopped), true);
        const QStringList enabledTransports = settings_->value(QStringLiteral("cores/torEnabledTransports"),
            QStringList{QStringLiteral("obfs4"), QStringLiteral("snowflake"), QStringLiteral("webtunnel"),
                        QStringLiteral("meek_lite"), QStringLiteral("conjure"), QStringLiteral("dnstt")}).toStringList();
        managedTorOptions.insert(QStringLiteral("enabledTransports"), QJsonArray::fromStringList(enabledTransports));
        managedTorOptions.remove(QStringLiteral("torExecutable"));
        instance.optionsJson = QJsonDocument(managedTorOptions).toJson(QJsonDocument::Compact);
        const QString instanceDirectory = StoragePaths::torServiceDirectory();
        const QString torDataDirectory = QDir(instanceDirectory).filePath(QStringLiteral("tor-data"));
        if (!QDir().mkpath(torDataDirectory)) {
            emit operationCompleted(false, QStringLiteral("Unable to create the private Tor data directory."));
            return;
        }
        const QString controlPortFile = QDir(instanceDirectory).filePath(QStringLiteral("control-port"));
        const QString torrcPath = QDir(instanceDirectory).filePath(QStringLiteral("torrc"));
        const TorConfigBuildResult torConfig = TorConfigBuilder().build(instance, torDataDirectory, controlPortFile);
        if (!torConfig.ok) {
            emit operationCompleted(false, QStringLiteral("Unable to build Tor configuration: %1").arg(torConfig.error));
            return;
        }
        QStringList requiredLyrebirdProtocols;
        bool requiresSnowflake = false;
        for (QString bridge : TorConfigBuilder::bridgeLines(instance.optionsJson)) {
            QString protocol = bridge.section(QLatin1Char(' '), 0, 0).toLower();
            if (protocol == QStringLiteral("meek-azure")) protocol = QStringLiteral("meek_lite");
            if (protocol == QStringLiteral("snowflake")) {
                requiresSnowflake = true;
            } else if (protocol == QStringLiteral("obfs4") || protocol == QStringLiteral("webtunnel")
                       || protocol == QStringLiteral("meek_lite")) {
                if (!requiredLyrebirdProtocols.contains(protocol)) requiredLyrebirdProtocols.append(protocol);
            }
        }
        const QString ptStateDirectory = QDir(instanceDirectory).filePath(QStringLiteral("pt-state"));
        if (!requiredLyrebirdProtocols.isEmpty()) {
            const QString lyrebirdPath = managedTransportPlugins.value(QStringLiteral("lyrebird")).toString();
            const QString preflightError = preflightTorManagedTransport(lyrebirdPath,
                requiredLyrebirdProtocols.join(QLatin1Char(',')), torBundleDirectory.absolutePath(),
                QDir(ptStateDirectory).filePath(QStringLiteral("lyrebird")));
            if (!preflightError.isEmpty()) {
                appendCoreLog(instanceId, QStringLiteral("Pluggable transport preflight failed: ") + preflightError, true);
                emit operationCompleted(false, QStringLiteral("Tor transport cannot start: %1").arg(preflightError));
                return;
            }
        }
        if (requiresSnowflake) {
            const QString snowflakePath = managedTransportPlugins.value(QStringLiteral("snowflake")).toString();
            const QString preflightError = preflightTorManagedTransport(snowflakePath,
                QStringLiteral("snowflake"), torBundleDirectory.absolutePath(),
                QDir(ptStateDirectory).filePath(QStringLiteral("snowflake")));
            if (!preflightError.isEmpty()) {
                appendCoreLog(instanceId, QStringLiteral("Snowflake preflight failed: ") + preflightError, true);
                emit operationCompleted(false, QStringLiteral("Snowflake transport cannot start: %1").arg(preflightError));
                return;
            }
        }
        for (const QString& warning : torConfig.warnings) {
            appendCoreLog(instanceId, QStringLiteral("warning: ") + warning, true);
            emit logMessage(QStringLiteral("Tor [%1]: %2").arg(instanceId.toString(QUuid::WithoutBraces).left(8), warning), 1);
        }
        QSaveFile torrc(torrcPath);
        const QByteArray torrcBytes = torConfig.torrc.toUtf8();
        if (!torrc.open(QIODevice::WriteOnly | QIODevice::Text)
            || torrc.write(torrcBytes) != torrcBytes.size() || !torrc.commit()) {
            emit operationCompleted(false, QStringLiteral("Unable to write Tor configuration: %1").arg(torrc.errorString()));
            return;
        }
        const QString torWorkingDirectory = torBundleDirectory.absolutePath();
        const QString validationError = verifyTorConfiguration(torExecutable, torrcPath, torWorkingDirectory);
        if (!validationError.isEmpty()) {
            appendCoreLog(instanceId, QStringLiteral("Tor configuration validation failed: ") + validationError, true);
            emit operationCompleted(false, validationError);
            return;
        }
        appendCoreLog(instanceId, QStringLiteral("Tor runtime executable: %1").arg(torExecutable), true);
        appendCoreLog(instanceId, QStringLiteral("Tor runtime working directory: %1").arg(torWorkingDirectory), true);
        appendCoreLog(instanceId, QStringLiteral("Tor runtime configuration: %1 (verified)").arg(torrcPath), true);
        CoreProcess* process = coreProcessManager_->start(instanceId, torExecutable,
            {QStringLiteral("-f"), torrcPath}, torWorkingDirectory);
        if (!process) {
            emit operationCompleted(false, QStringLiteral("The Tor process for this Instance could not be started."));
            return;
        }
        torBootstrapPercent_[instanceId] = 0;
        torVerifiedExitIps_.remove(instanceId);
        torSocksVerificationAttempts_.remove(instanceId);
        torSocksVerificationScheduled_.remove(instanceId);
        torSocksVerificationRequestByInstance_.remove(instanceId);
        for (auto it = torSocksVerificationRequests_.begin(); it != torSocksVerificationRequests_.end();) {
            if (it.value() == instanceId) it = torSocksVerificationRequests_.erase(it);
            else ++it;
        }
        connect(process, &CoreProcess::stateChanged, this, [this, instanceId](InstanceState state) { onCoreProcessStateChanged(instanceId, state); });
        connect(process, &CoreProcess::logMessage, this, [this, instanceId](const QString& message) { onCoreProcessLog(instanceId, message); });
        connect(process, &CoreProcess::processError, this, [this, instanceId](const QString& error) { onCoreProcessError(instanceId, error); });
        connect(process, &CoreProcess::finished, this, [this, instanceId](int code, QProcess::ExitStatus status) { onCoreProcessFinished(instanceId, code, status); });
        emit operationCompleted(true, QStringLiteral("Tor Instance starting; waiting for bootstrap completion."));
        return;
    }

    if (instance.coreType != CoreType::Xray && instance.coreType != CoreType::SingBox && instance.coreType != CoreType::Concord) {
        emit operationCompleted(false, QStringLiteral("This Instance has no supported managed Core selected"));
        return;
    }

    if (instance.coreType == CoreType::Concord && instance.rawConfig.trimmed().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Import a Clash YAML profile for this Concord Instance before starting it."));
        return;
    }
    if (instance.warpEnabled && !instance.rawConfig.trimmed().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Cloudflare WARP is enabled for %1, but a custom JSON override bypasses managed routing. Clear the override or disable WARP.").arg(instance.name));
        return;
    }
    QList<Server> selectedServers;
    if (instance.rawConfig.trimmed().isEmpty()) {
        const auto warpServer = instance.warpEnabled
            ? instance_warp::findManagedWarpServer(serversByProfile.value(instance.profileId))
            : std::optional<Server>{};
        if (instance.warpEnabled && !warpServer.has_value()) {
            emit operationCompleted(false, QStringLiteral("Cloudflare WARP is enabled for %1, but the managed WARP server is missing from its Profile. Disable WARP for this Instance or add it again from the WARP Manager.").arg(instance.name));
            return;
        }
        const auto resolution = instance_warp::resolveInstanceServers(
            serversByProfile.value(instance.profileId), instance, warpServer, materializeInstanceSocks);
        if (!resolution.ok()) {
            emit operationCompleted(false, QStringLiteral("Unable to resolve the selected server: %1").arg(resolution.error));
            return;
        }
        selectedServers = resolution.servers;
    }
    if (instance.warpEnabled && instance.coreType != CoreType::SingBox) {
        emit operationCompleted(false, QStringLiteral("Cloudflare WARP requires the sing-box core; disable WARP for %1 or switch its core.").arg(instance.name));
        return;
    }
    QString config;
    QString apiSecret;
    if (instance.rawConfig.trimmed().isEmpty()) {
        if (instance.coreType == CoreType::Xray) {
            XrayConfigBuilder builder;
            const auto result = builder.build(instance, selectedServers);
            if (!result.ok) {
                emit operationCompleted(false, QStringLiteral("Failed to build Xray config: %1").arg(result.error));
                return;
            }
            config = result.document.toJson(QJsonDocument::Compact);
        } else {
            // Generate API secret for sing-box clash API (traffic stats)
            apiSecret = QUuid::createUuid().toString(QUuid::WithoutBraces);
            SingBoxConfigBuilder builder;
            const auto result = builder.build(instance, selectedServers, apiSecret);
            if (!result.ok) {
                emit operationCompleted(false, QStringLiteral("Failed to build sing-box config: %1").arg(result.error));
                return;
            }
            config = result.document.toJson(QJsonDocument::Compact);
            // Store the secret for traffic stats fetching
            singBoxApiSecrets_[instanceId] = apiSecret;
        }
    } else {
        config = instance.rawConfig;
        if (instance.coreType != CoreType::Concord) {
            QJsonParseError parseError;
            const QJsonDocument rawDocument = QJsonDocument::fromJson(config.toUtf8(), &parseError);
            if (parseError.error != QJsonParseError::NoError || !rawDocument.isObject()) {
                emit operationCompleted(false, QStringLiteral("The custom configuration is not valid JSON"));
                return;
            }
        }
    }

    if (config.trimmed().isEmpty()) {
        emit operationCompleted(false, instance.coreType == CoreType::Concord ? QStringLiteral("Import a Clash YAML profile before starting Concord.") : QStringLiteral("Select a Profile and server or provide a raw JSON config"));
        return;
    }

    QString executablePath;
    QStringList arguments;
    if (instance.coreType == CoreType::Concord) {
        executablePath = getManagedCorePath(3);
        if (!isCoreInstalled(3)) {
            emit operationCompleted(false, QStringLiteral("Concord executable not found. Install the official Linux/Windows binary and select it in Core Manager."));
            return;
        }
    } else if (instance.coreType == CoreType::Xray) {
        static XrayAdapter adapter;
        executablePath = adapter.findExecutable(QCoreApplication::applicationDirPath());
        if (executablePath.isEmpty() || !QFileInfo::exists(executablePath)) {
            emit operationCompleted(false, QStringLiteral("Xray executable not found"));
            return;
        }
    } else {
        static SingBoxAdapter adapter;
        executablePath = adapter.findExecutable(QCoreApplication::applicationDirPath());
        if (executablePath.isEmpty() || !QFileInfo::exists(executablePath)) {
            const bool lxSelected = settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool();
            emit operationCompleted(false, lxSelected
                ? QStringLiteral("sing-box-lx is selected but its verified executable is unavailable. Upstream sing-box fallback is disabled.")
                : QStringLiteral("sing-box executable not found"));
            return;
        }
        if (settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool()) {
            const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executablePath);
            if (!runtime.valid || !runtime.singBoxLx) {
                emit operationCompleted(false, QStringLiteral("Selected sing-box-lx executable failed its pinned version/build-tag check: %1")
                    .arg(runtime.error));
                return;
            }
        }
    }

    auto configDirectory = QSharedPointer<QTemporaryDir>::create();
    if (!configDirectory->isValid()) {
        emit operationCompleted(false, QStringLiteral("Failed to create temporary directory for config"));
        return;
    }

    const QString configPath = configDirectory->filePath(instance.coreType == CoreType::Concord ? QStringLiteral("config.yaml") : QStringLiteral("config.json"));
    QString concordHome;
    if (instance.coreType == CoreType::Concord) {
        concordHome = QDir(StoragePaths::instanceDirectory(instance.id)).filePath(QStringLiteral("concord"));
        if (!QDir().mkpath(concordHome)) {
            emit operationCompleted(false, QStringLiteral("Cannot create the isolated Concord data directory for this Instance."));
            return;
        }
    }
    QSaveFile configFile(configPath);
    if (!configFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Failed to write Core configuration: %1").arg(configFile.errorString()));
        return;
    }
    if (configFile.write(config.toUtf8()) != config.toUtf8().size() || !configFile.commit()) {
        emit operationCompleted(false, QStringLiteral("Failed to save Core configuration: %1").arg(configFile.errorString()));
        return;
    }
    if (!QFile::setPermissions(configPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        emit operationCompleted(false, QStringLiteral("Cannot restrict the generated Core configuration to owner-only permissions."));
        return;
    }

    // Validate with the exact selected executable before opening a listener.
    const CoreValidationResult nativeValidation = CoreValidationRunner::validateFile(
        instance.coreType, executablePath, configPath, concordHome);
    if (!nativeValidation.valid) {
        emit operationCompleted(false, QStringLiteral("%1 rejected this configuration: %2")
            .arg(instance.coreType == CoreType::Xray ? QStringLiteral("Xray")
                : instance.coreType == CoreType::Concord ? QStringLiteral("Concord")
                : QStringLiteral("sing-box"),
                nativeValidation.error));
        return;
    }

    if (instance.coreType == CoreType::Xray) {
        static XrayAdapter adapter;
        arguments = adapter.argumentsForConfig(configPath);
    } else if (instance.coreType == CoreType::Concord) {
        arguments = {QStringLiteral("-d"), concordHome, QStringLiteral("run"), QStringLiteral("-c"), configPath};
    } else {
        static SingBoxAdapter adapter;
        arguments = adapter.argumentsForConfig(configPath);
    }

    CoreProcess* process = coreProcessManager_->start(instanceId, executablePath, arguments, configDirectory->path());
    if (!process) {
        emit operationCompleted(false, QStringLiteral("The Core process for this Instance could not be started"));
        return;
    }

    // Keep the configuration file alive for the entire asynchronous Core process lifetime.
    instanceConfigDirectories_.insert(instanceId, configDirectory);

    connect(process, &CoreProcess::stateChanged, this, [this, instanceId](InstanceState state) {
        onCoreProcessStateChanged(instanceId, state);
    });
    connect(process, &CoreProcess::logMessage, this, [this, instanceId](const QString& message) {
        onCoreProcessLog(instanceId, message);
    });
    connect(process, &CoreProcess::processError, this, [this, instanceId](const QString& error) {
        onCoreProcessError(instanceId, error);
    });
    connect(process, &CoreProcess::finished, this, [this, instanceId](int exitCode, QProcess::ExitStatus exitStatus) {
        onCoreProcessFinished(instanceId, exitCode, exitStatus);
    });

    emit operationCompleted(true, QStringLiteral("Instance starting..."));
}

bool ApplicationController::stopDependentInstances(const QUuid& upstreamInstanceId) {
    const QList<Instance> allInstances = allManagedInstances();
    QHash<QUuid, QList<QUuid>> dependentMap;
    QHash<QUuid, QString> dependencyErrors;
    for (const Instance& candidate : allInstances) {
        if (candidate.profileId.isNull() || candidate.serverId.isNull()) continue;
        const auto profileServers = profileRepository_->servers(candidate.profileId);
        if (!profileRepository_->lastError().isEmpty()) {
            dependencyErrors.insert(candidate.id, profileRepository_->lastError());
            continue;
        }
        const auto collected = collectServerInstanceDependencies(profileServers, candidate);
        if (!collected.error.isEmpty()) {
            dependencyErrors.insert(candidate.id, collected.error);
            continue;
        }
        for (const QUuid& dependencyId : collected.instanceIds)
            dependentMap[dependencyId].append(candidate.id);
    }
    const auto stopOrder = resolveInstanceStartOrder(
        allInstances, dependentMap, upstreamInstanceId, dependencyErrors);
    if (!stopOrder.ok()) {
        const auto upstream = findManagedInstance(upstreamInstanceId);
        appendCoreLog(upstreamInstanceId, QStringLiteral("Dependency shutdown refused: ") + stopOrder.error,
            upstream && upstream->coreType == CoreType::Tor);
        return false;
    }
    // The inverted graph returns deepest dependents first. Validate the entire
    // closure before mutating any process state.
    for (const QUuid& dependentId : stopOrder.startOrder)
        stopInstanceCore(dependentId, false);
    return true;
}

bool ApplicationController::stopInstanceCore(const QUuid& instanceId, bool stopDependents) {
    if (stopDependents && !stopDependentInstances(instanceId))
        return false;

    pendingDependencyStarts_.remove(instanceId);
    pendingDependencyIds_.remove(instanceId);
    torSmartConnectCandidates_.remove(instanceId);
    torSmartConnectIndex_.remove(instanceId);
    torSmartConnectGeneration_.remove(instanceId);
    torSmartConnectRestartPending_.remove(instanceId);
    coreProcessManager_->stop(instanceId);
    singBoxApiSecrets_.remove(instanceId);
    if (torControlClients_.contains(instanceId))
        torControlClients_.value(instanceId)->cancel();
    return true;
}

QString ApplicationController::generateUniqueProfileName(const QString& baseName) const {
    const QString normalizedBase = baseName.trimmed().isEmpty() ? QStringLiteral("Profile") : baseName.trimmed();
    QString name = normalizedBase;
    int suffix = 1;
    const auto profiles = profileRepository_->profiles();

    while (std::any_of(profiles.cbegin(), profiles.cend(),
                       [&name](const Profile& profile) {
                           return profile.name.compare(name, Qt::CaseInsensitive) == 0;
                       })) {
        name = QString("%1 %2").arg(normalizedBase).arg(++suffix);
    }
    return name;
}

QString ApplicationController::generateUniqueServerName(const QString& baseName, const QString& profileId) const {
    QString name = baseName;
    int suffix = 1;
    QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    if (!profileRepository_->lastError().isEmpty()) {
        reportProfileReadError();
        return {};
    }

    while (std::any_of(servers.cbegin(), servers.cend(),
                       [&name](const Server& s) { return s.name == name; })) {
        name = QString("%1 %2").arg(baseName).arg(++suffix);
    }
    return name;
}

void ApplicationController::enqueueLatencyTest(const QString& profileId, const QString& serverId) {
    latencyQueue_.enqueue({profileId, serverId});
    processLatencyQueue();
}

void ApplicationController::processLatencyQueue() {
    const QSettings prefs;
    const int kParallel = qBound(1, prefs.value("deck/tcpParallel", 64).toInt(), 256);
    const int kTimeoutMs = qBound(500, prefs.value("deck/tcpTimeoutMs", 3000).toInt(), 15000);
    const QString tcpTargetUrl = prefs.value("deck/tcpTestUrl").toString().trimmed();
    while (!latencyQueue_.isEmpty() && latencyActiveProbes_.size() < kParallel) {
        const auto [profileId, serverId] = latencyQueue_.dequeue();
        const QUuid uuid(serverId);
        if (!latencyTargets_.contains(uuid)) {
            const auto servers = profileRepository_->servers(QUuid(profileId));
            if (!profileRepository_->lastError().isEmpty()) {
                emit operationCompleted(false, profileRepository_->lastError());
                latencyQueue_.clear();
                latencyBatchActive_ = false;
                latencyTargets_.clear();
                return;
            }
            for (const auto& s : servers) latencyTargets_.insert(s.id, s);
        }
        Server server = latencyTargets_.value(uuid);
        if (server.id.isNull() || server.protocol == QStringLiteral("chain")) {
            ++latencyCompleted_;
            continue;
        }
        QJsonParseError settingsError;
        const QJsonDocument serverSettings = QJsonDocument::fromJson(server.settingsJson.toUtf8(), &settingsError);
        const QString upstreamRef = settingsError.error == QJsonParseError::NoError && serverSettings.isObject()
            ? serverSettings.object().value(QStringLiteral("coreDeckInstanceId")).toString().trimmed() : QString();
        if (!upstreamRef.isEmpty()) {
            const QUuid upstreamId(upstreamRef);
            const auto upstream = findManagedInstance(upstreamId);
            const Instance* registered = instanceRegistry_->find(upstreamId);
            if (!upstream || !registered || registered->state != InstanceState::Running
                || (upstream->coreType == CoreType::Tor && torBootstrapPercent_.value(upstreamId, 0) < 100)) {
                profileRepository_->saveServerTestResult(uuid, QStringLiteral("tcp"), false,
                    QStringLiteral("Referenced CoreDeck SOCKS Instance is not running and ready."), -1.0);
                tcpLatencyMs_[uuid] = -1;
                ++latencyCompleted_;
                emitUiDataChanged();
                continue;
            }
            server.address = QStringLiteral("127.0.0.1");
            server.port = upstream->socksPort;
        }
        if (!tcpTargetUrl.isEmpty()) {
            const QUrl target(tcpTargetUrl);
            if (!target.isValid() || target.host().isEmpty()
                || (target.scheme() != QStringLiteral("http") && target.scheme() != QStringLiteral("https"))) {
                profileRepository_->saveServerTestResult(uuid, QStringLiteral("tcp"), false,
                    QStringLiteral("Configured TCP ping target URL is invalid."), -1.0);
                tcpLatencyMs_[uuid] = -1;
                ++latencyCompleted_;
                emitUiDataChanged();
                continue;
            }
            const int targetPort = target.port(target.scheme() == QStringLiteral("https") ? 443 : 80);
            if (targetPort < 1 || targetPort > 65535) {
                profileRepository_->saveServerTestResult(uuid, QStringLiteral("tcp"), false,
                    QStringLiteral("Configured TCP ping target has an invalid port."), -1.0);
                tcpLatencyMs_[uuid] = -1;
                ++latencyCompleted_;
                emitUiDataChanged();
                continue;
            }
            server.address = target.host();
            server.port = static_cast<quint16>(targetPort);
        }
        auto* probe = new LatencyProbe(this);
        latencyActiveProbes_.insert(probe);
        // Queued: a probe may fail synchronously inside start().
        connect(probe, &LatencyProbe::finished, this, [this, probe, uuid](bool success, qint64 ms, const QString& error) {
            if (!latencyActiveProbes_.remove(probe)) return;
            probe->deleteLater();
            profileRepository_->saveServerTestResult(uuid, QStringLiteral("tcp"), success,
                success ? QStringLiteral("%1 ms").arg(ms) : error, success ? static_cast<double>(ms) : -1.0);
            tcpLatencyMs_[uuid] = success ? ms : -1;
            ++latencyCompleted_;
            emitUiDataChanged();
            processLatencyQueue();
        }, Qt::QueuedConnection);
        probe->start(server.address, server.port, kTimeoutMs);
    }
    if (latencyQueue_.isEmpty() && latencyActiveProbes_.isEmpty()) {
        latencyBatchActive_ = false;
        latencyTargets_.clear();
        emitUiDataChanged();
    }
}

QVariantMap ApplicationController::serverDetailsFromUi(const QString& profileId, const QString& serverId) const {
    const auto servers = profileRepository_->servers(QUuid(profileId));
    reportProfileReadError();
    if (!profileRepository_->lastError().isEmpty()) return {};
    for (const Server& s : servers) {
        if (s.id != QUuid(serverId)) continue;
        return {{"name", s.name}, {"protocol", s.protocol}, {"address", s.address}, {"port", s.port},
                {"settings", QJsonDocument::fromJson(s.settingsJson.toUtf8()).object().toVariantMap()},
                {"tcp", s.tcpTestResult}, {"real", s.realTestResult}, {"speed", s.speedTestResult}};
    }
    return {};
}

bool ApplicationController::saveRoutingFromUi(const QString& instanceId, const QString& rulesJson, const QString& dnsJson) {
    const auto selected = findManagedInstance(QUuid(instanceId));
    if (selected && selected->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor has separate service settings and does not use Instance routing rules."));
        return false;
    }

    auto instance = findManagedInstance(QUuid(instanceId));
    if (!instance) return false;
    if (!QJsonDocument::fromJson(rulesJson.toUtf8()).isArray()) {
        emit operationCompleted(false, QStringLiteral("Routing rules must be a JSON array."));
        return false;
    }
    const DnsPolicyResult dnsPolicy = DnsPolicy::build(dnsJson);
    if (!dnsPolicy.ok) {
        emit operationCompleted(false, QStringLiteral("DNS policy is invalid: %1").arg(dnsPolicy.error));
        return false;
    }
    if (instance->coreType == CoreType::Xray && !dnsPolicy.xrayError.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("This DNS policy cannot run on Xray: %1").arg(dnsPolicy.xrayError));
        return false;
    }
    if (instance->coreType == CoreType::SingBox && !dnsPolicy.singBoxError.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("This DNS policy cannot run on sing-box: %1").arg(dnsPolicy.singBoxError));
        return false;
    }
    instance->routingRulesJson = rulesJson;
    instance->dnsJson = dnsJson;
    if (!saveManagedInstance(*instance)) {
        emit operationCompleted(false, QStringLiteral("Unable to save routing"));
        return false;
    }
    emitUiDataChanged();
    return true;
}

void ApplicationController::scanTorBridgesFromUi(const QString& newlineSeparatedBridgeLines) {
    QStringList lines;
    const QStringList input = newlineSeparatedBridgeLines.split(QLatin1Char('\n'));
    for (const QString& line : input) {
        const QString candidate = line.trimmed();
        if (!candidate.isEmpty() && !candidate.startsWith(QLatin1Char('#')))
            lines.append(candidate);
    }
    qInfo().noquote() << "[TorBridgeScanner] QML submitted" << lines.size() << "bridge line(s)";
    scanTorBridges(lines);
}

void ApplicationController::scanTorBridges(const QStringList& bridgeLines) {
    qInfo().noquote() << "[TorBridgeScanner] scan requested:" << bridgeLines.size() << "candidate(s)";
    if (!torBridgeScanner_) {
        qWarning() << "[TorBridgeScanner] scanner is unavailable; controller initialization did not create it";
        for (const QString& line : bridgeLines) {
            emit torBridgeResult(QVariantMap{
                {QStringLiteral("line"), line},
                {QStringLiteral("transport"), QStringLiteral("unknown")},
                {QStringLiteral("reachable"), false},
                {QStringLiteral("tested"), true},
                {QStringLiteral("testMethod"), QStringLiteral("Scanner unavailable")},
                {QStringLiteral("status"), QStringLiteral("Scanner is unavailable; check CoreDeck initialization logs")}
            });
        }
        emit torBridgeScanProgress(bridgeLines.size(), bridgeLines.size());
        emit torBridgeScanFinished(0, bridgeLines.size(), false);
        return;
    }
    QMetaObject::invokeMethod(torBridgeScanner_, "scan", Qt::QueuedConnection,
                              Q_ARG(QStringList, bridgeLines));
}

void ApplicationController::cancelTorBridgeScan() {
    if (torBridgeScanner_)
        QMetaObject::invokeMethod(torBridgeScanner_, "cancel", Qt::QueuedConnection);
}

void ApplicationController::fetchTorBridgeSource(const QString& transport, const QString& category, const QString& ipVersion) {
    qInfo().noquote() << "[TorBridgeSource] fetch requested:" << transport << category << ipVersion;
    if (torBridgeSourceClient_) {
        torBridgeSourceClient_->fetch(transport, category, ipVersion);
        return;
    }
    emit torBridgeSourceFetched({}, {}, QStringLiteral("Bridge source client is unavailable; check CoreDeck initialization logs"));
}

void ApplicationController::cancelTorBridgeSourceFetch() {
    if (torBridgeSourceClient_) torBridgeSourceClient_->cancel();
}

TorControlClient* ApplicationController::torControlClientFor(const QUuid& instanceId) {
    if (torControlClients_.contains(instanceId))
        return torControlClients_.value(instanceId);
    auto* client = new TorControlClient(this);
    torControlClients_.insert(instanceId, client);
    connect(client, &TorControlClient::finished, this,
        [this, instanceId](bool success, const QString& message) {
            emit torIdentityFinished(instanceId.toString(QUuid::WithoutBraces), success, message);
        });
    connect(client, &TorControlClient::trafficStatsReceived, this,
        [this, instanceId](quint64 bytesRead, quint64 bytesWritten) {
            trafficCounters_[instanceId] = {bytesWritten, bytesRead};
            trafficCoreCounters_[instanceId] = {bytesWritten, bytesRead};
            emit instanceTrafficUpdated(instanceId, bytesWritten, bytesRead);
            emitUiDataChanged();
        });
    return client;
}

void ApplicationController::setClipboardTextFromUi(const QString& text) {
    if (QGuiApplication::clipboard())
        QGuiApplication::clipboard()->setText(text);
}

QString ApplicationController::clipboardTextFromUi() const {
    return QGuiApplication::clipboard() ? QGuiApplication::clipboard()->text() : QString();
}

QStringList ApplicationController::prioritizeTorBridgeCandidatesFromUi(
    const QVariantList& probeResults, const QStringList& fallbackLines) const {
    return TorBridgeScanner::prioritizeForSmartConnect(probeResults, fallbackLines);
}

void ApplicationController::smartConnectTorFromUi(const QString& instanceId, const QStringList& candidates) {
    const QUuid id(instanceId);
    auto instance = findManagedInstance(id);
    if (!instance || instance->coreType != CoreType::Tor) {
        emit torSmartConnectFinished(instanceId, false, QStringLiteral("Select a Tor Instance first."));
        return;
    }
    QJsonParseError parseError;
    QJsonDocument optionsDocument = QJsonDocument::fromJson(
        instance->optionsJson.trimmed().isEmpty() ? QByteArrayLiteral("{}") : instance->optionsJson.toUtf8(),
        &parseError);
    if (parseError.error != QJsonParseError::NoError || !optionsDocument.isObject()) {
        emit torSmartConnectFinished(instanceId, false, QStringLiteral("Tor options are invalid JSON."));
        return;
    }
    QJsonObject options = optionsDocument.object();
    options.insert(QStringLiteral("bridges"), QJsonArray::fromStringList(candidates));
    QString bridgeError;
    const QStringList clean = TorConfigBuilder::bridgeLines(
        QString::fromUtf8(QJsonDocument(options).toJson(QJsonDocument::Compact)), &bridgeError);
    if (!bridgeError.isEmpty() || clean.isEmpty()) {
        emit torSmartConnectFinished(instanceId, false,
            bridgeError.isEmpty() ? QStringLiteral("No bridge candidates were provided.") : bridgeError);
        return;
    }

    if (!stopDependentInstances(id)) {
        emit torSmartConnectFinished(instanceId, false,
            QStringLiteral("Smart Connect was cancelled because dependent Instances could not be stopped safely."));
        return;
    }
    torSmartConnectCandidates_.insert(id, clean);
    torSmartConnectIndex_.insert(id, 0);
    torSmartConnectGeneration_[id] = torSmartConnectGeneration_.value(id, 0) + 1;
    options.insert(QStringLiteral("bridges"), QJsonArray{clean.first()});
    instance->optionsJson = QString::fromUtf8(QJsonDocument(options).toJson(QJsonDocument::Compact));
    if (!saveManagedInstance(*instance)) {
        torSmartConnectCandidates_.remove(id);
        torSmartConnectIndex_.remove(id);
        emit torSmartConnectFinished(instanceId, false, QStringLiteral("Unable to save the selected Tor bridge."));
        return;
    }
    torBootstrapPercent_.remove(id);
    appendCoreLog(id, QStringLiteral("Smart Connect: trying bridge 1 of %1.").arg(clean.size()), true);

    CoreProcess* existingProcess = coreProcessManager_->find(id);
    const bool processActive = existingProcess
        && (existingProcess->isRunning() || existingProcess->state() == InstanceState::Starting
            || existingProcess->state() == InstanceState::Stopping);
    if (processActive) {
        torSmartConnectRestartPending_.insert(id);
        if (existingProcess->isRunning())
            coreProcessManager_->stop(id);
        else
            QTimer::singleShot(250, this, [this, id] {
                if (torSmartConnectRestartPending_.contains(id))
                    coreProcessManager_->stop(id);
            });
    } else {
        startInstanceCore(id);
        if (!coreProcessManager_->find(id)) {
            torSmartConnectCandidates_.remove(id);
            torSmartConnectIndex_.remove(id);
            emit torSmartConnectFinished(instanceId, false, QStringLiteral("Tor could not start with the selected bridge configuration."));
            return;
        }
        armTorSmartConnectAttempt(id);
    }
    emitUiDataChanged();
}

void ApplicationController::armTorSmartConnectAttempt(const QUuid& instanceId) {
    const int generation = torSmartConnectGeneration_.value(instanceId, 0);
    QTimer::singleShot(45000, this, [this, instanceId, generation] {
        if (!torSmartConnectCandidates_.contains(instanceId)
            || torSmartConnectGeneration_.value(instanceId, 0) != generation)
            return;
        if (torSocksVerificationRequestByInstance_.contains(instanceId)
            || torSocksVerificationScheduled_.contains(instanceId)) {
            QTimer::singleShot(10000, this, [this, instanceId, generation] {
                if (torSmartConnectCandidates_.contains(instanceId)
                    && torSmartConnectGeneration_.value(instanceId, 0) == generation)
                    armTorSmartConnectAttempt(instanceId);
            });
            return;
        }
        if (torBootstrapPercent_.value(instanceId, 0) >= 100) {
            torSmartConnectCandidates_.remove(instanceId);
            torSmartConnectIndex_.remove(instanceId);
            emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), true,
                QStringLiteral("Tor bootstrapped successfully."));
            return;
        }
        appendCoreLog(instanceId, QStringLiteral("Smart Connect: bootstrap timeout; trying the next bridge."), true);
        advanceTorSmartConnect(instanceId);
    });
}

void ApplicationController::advanceTorSmartConnect(const QUuid& instanceId) {
    if (!torSmartConnectCandidates_.contains(instanceId)) return;
    if (torBootstrapPercent_.value(instanceId, 0) >= 100) {
        torSmartConnectCandidates_.remove(instanceId);
        torSmartConnectIndex_.remove(instanceId);
        torSmartConnectRestartPending_.remove(instanceId);
        emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), true,
            QStringLiteral("Tor bootstrapped successfully."));
        return;
    }

    const QStringList candidates = torSmartConnectCandidates_.value(instanceId);
    const int nextIndex = torSmartConnectIndex_.value(instanceId, 0) + 1;
    if (nextIndex >= candidates.size()) {
        torSmartConnectCandidates_.remove(instanceId);
        torSmartConnectIndex_.remove(instanceId);
        torSmartConnectRestartPending_.remove(instanceId);
        emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), false,
            QStringLiteral("All scanned bridge candidates failed to bootstrap Tor."));
        if (coreProcessManager_->find(instanceId))
            coreProcessManager_->stop(instanceId);
        return;
    }

    torSmartConnectIndex_.insert(instanceId, nextIndex);
    const int generation = torSmartConnectGeneration_.value(instanceId, 0) + 1;
    torSmartConnectGeneration_.insert(instanceId, generation);
    auto instance = findManagedInstance(instanceId);
    if (!instance) {
        torSmartConnectCandidates_.remove(instanceId);
        torSmartConnectIndex_.remove(instanceId);
        emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), false,
            QStringLiteral("Tor Instance disappeared during Smart Connect."));
        return;
    }
    QJsonParseError parseError;
    QJsonDocument document = QJsonDocument::fromJson(instance->optionsJson.toUtf8(), &parseError);
    QJsonObject options = parseError.error == QJsonParseError::NoError && document.isObject()
        ? document.object() : QJsonObject{};
    options.insert(QStringLiteral("bridges"), QJsonArray{candidates.at(nextIndex)});
    instance->optionsJson = QString::fromUtf8(QJsonDocument(options).toJson(QJsonDocument::Compact));
    if (!saveManagedInstance(*instance)) {
        torSmartConnectCandidates_.remove(instanceId);
        torSmartConnectIndex_.remove(instanceId);
        emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), false,
            QStringLiteral("Unable to persist the next Smart Connect bridge."));
        return;
    }

    appendCoreLog(instanceId, QStringLiteral("Smart Connect: trying bridge %1 of %2.")
        .arg(nextIndex + 1).arg(candidates.size()), true);
    CoreProcess* existingProcess = coreProcessManager_->find(instanceId);
    const bool processActive = existingProcess
        && (existingProcess->isRunning() || existingProcess->state() == InstanceState::Starting
            || existingProcess->state() == InstanceState::Stopping);
    if (processActive) {
        torSmartConnectRestartPending_.insert(instanceId);
        if (existingProcess->isRunning())
            coreProcessManager_->stop(instanceId);
        else
            QTimer::singleShot(250, this, [this, instanceId] {
                if (torSmartConnectRestartPending_.contains(instanceId))
                    coreProcessManager_->stop(instanceId);
            });
    } else {
        startInstanceCore(instanceId);
        if (!coreProcessManager_->find(instanceId)) {
            torSmartConnectCandidates_.remove(instanceId);
            torSmartConnectIndex_.remove(instanceId);
            emit torSmartConnectFinished(instanceId.toString(QUuid::WithoutBraces), false,
                QStringLiteral("Tor could not start with the next bridge configuration."));
            return;
        }
        armTorSmartConnectAttempt(instanceId);
    }
}

void ApplicationController::requestTorNewIdentityFromUi(const QString& instanceId) {
    const QUuid id(instanceId);
    const auto instance = findManagedInstance(id);
    const Instance* registered = instanceRegistry_->find(id);
    if (!instance || instance->coreType != CoreType::Tor || !registered
        || registered->state != InstanceState::Running || torBootstrapPercent_.value(id, 0) < 100) {
        emit torIdentityFinished(id.toString(QUuid::WithoutBraces), false, QStringLiteral("Tor must be running and fully bootstrapped before requesting a new identity."));
        return;
    }
    TorControlClient* control = torControlClientFor(id);
    if (control->isBusy()) {
        emit torIdentityFinished(id.toString(QUuid::WithoutBraces), false,
            QStringLiteral("Another Tor ControlPort request is already in progress."));
        return;
    }
    control->requestNewIdentity(StoragePaths::torServiceDirectory());
}

bool ApplicationController::saveOptionsFromUi(const QString& instanceId, const QString& optionsJson) {
    const auto selected = findManagedInstance(QUuid(instanceId));
    if (selected && selected->coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Use the Tor service settings page to change Tor options."));
        return false;
    }

    auto instance = findManagedInstance(QUuid(instanceId));
    if (!instance || !QJsonDocument::fromJson(optionsJson.toUtf8()).isObject()) return false;
    instance->optionsJson = optionsJson;
    if (!saveManagedInstance(*instance)) {
        emit operationCompleted(false, QStringLiteral("Unable to save network options"));
        return false;
    }
    emitUiDataChanged();
    return true;
}

void ApplicationController::fetchThroughInstance(int requestId, const QString& instanceId,
                                                   const QString& url, const QString& headersJson) {
    const auto instance = findManagedInstance(QUuid(instanceId));
    if (!instance) {
        emit proxyFetchFinished(requestId, false, 0, QStringLiteral("Instance not found"));
        return;
    }
    if (instance->socksPort == 0) {
        emit proxyFetchFinished(requestId, false, 0, QStringLiteral("Instance SOCKS5 port is invalid"));
        return;
    }

    const QUrl targetUrl(url);
    if (!targetUrl.isValid() || targetUrl.host().isEmpty() ||
        (targetUrl.scheme() != QStringLiteral("http") && targetUrl.scheme() != QStringLiteral("https"))) {
        emit proxyFetchFinished(requestId, false, 0,
            QStringLiteral("IP/API request URL must be a valid HTTP or HTTPS URL"));
        return;
    }

    QJsonParseError headersError;
    const QJsonDocument headersDocument = QJsonDocument::fromJson(headersJson.toUtf8(), &headersError);
    if (headersError.error != QJsonParseError::NoError || !headersDocument.isObject()) {
        emit proxyFetchFinished(requestId, false, 0,
            QStringLiteral("Request headers must be a valid JSON object"));
        return;
    }

    const QJsonObject options = QJsonDocument::fromJson(instance->optionsJson.toUtf8()).object();
    fetchThroughInstanceAttempt(requestId, instanceId, targetUrl, headersDocument.object(),
        options.value(QStringLiteral("user")).toString(),
        options.value(QStringLiteral("pass")).toString(), 1);
}

void ApplicationController::fetchThroughInstanceAttempt(int requestId, const QString& instanceId,
                                                          const QUrl& url, const QJsonObject& headers,
                                                          const QString& user, const QString& pass,
                                                          int attempt) {
    const auto instance = findManagedInstance(QUuid(instanceId));
    if (!instance) {
        emit proxyFetchFinished(requestId, false, 0, QStringLiteral("Instance not found"));
        return;
    }

    // A dedicated manager with an explicit SOCKS5 proxy is used for every
    // request. There is deliberately no system-proxy or direct-network fallback.
    auto* manager = new QNetworkAccessManager(this);
    QNetworkProxy proxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"),
                        instance->socksPort, user, pass);
    proxy.setCapabilities(QNetworkProxy::TunnelingCapability |
                          QNetworkProxy::HostNameLookupCapability);
    manager->setProxy(proxy);

    QNetworkRequest request(url);
    request.setTransferTimeout(15000);
    request.setRawHeader("User-Agent", "CoreDeck/1.0");
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    for (auto it = headers.constBegin(); it != headers.constEnd(); ++it)
        request.setRawHeader(it.key().toUtf8(), it.value().toString().toUtf8());

    QNetworkReply* reply = manager->get(request);
    connect(reply, &QNetworkReply::finished, this,
        [this, reply, manager, requestId, instanceId, url, headers, user, pass, attempt] {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto networkError = reply->error();
            const QString errorString = reply->errorString();
            const QByteArray responseBytes = reply->read(512 * 1024);
            QString body = QString::fromUtf8(responseBytes);
            if (body.isEmpty() && networkError != QNetworkReply::NoError)
                body = errorString;

            const bool ok = networkError == QNetworkReply::NoError &&
                            status >= 200 && status < 300;
            const bool proxyNotReady =
                networkError == QNetworkReply::ConnectionRefusedError ||
                networkError == QNetworkReply::ProxyConnectionRefusedError ||
                networkError == QNetworkReply::ProxyConnectionClosedError ||
                networkError == QNetworkReply::ProxyNotFoundError ||
                networkError == QNetworkReply::ProxyTimeoutError;
            reply->deleteLater();
            manager->deleteLater();

            // Xray may report its process as started a little before the SOCKS
            // inbound is accepting connections. Retry only proxy-startup
            // failures; do not repeat remote DNS/TLS/HTTP failures needlessly.
            if (status == 0 && proxyNotReady && attempt < 6) {
                const int delayMs = qMin(2000, 500 * attempt);
                QTimer::singleShot(delayMs, this,
                    [this, requestId, instanceId, url, headers, user, pass, attempt] {
                        fetchThroughInstanceAttempt(requestId, instanceId, url, headers,
                                                    user, pass, attempt + 1);
                    });
                return;
            }

            emit proxyFetchFinished(requestId, ok, status, body);
        });
}

QString ApplicationController::timeInZone(const QString& ianaZone) const {
    const QTimeZone zone(ianaZone.toUtf8());
    if (!zone.isValid()) return {};
    return QDateTime::currentDateTimeUtc().toTimeZone(zone).toString(QStringLiteral("HH:mm"));
}

void ApplicationController::cancelTestsFromUi() {
    latencyQueue_.clear();
    for (LatencyProbe* probe : std::as_const(latencyActiveProbes_)) { probe->disconnect(this); probe->deleteLater(); }
    latencyActiveProbes_.clear();
    latencyTargets_.clear();
    latencyBatchActive_ = false;
    tunnelTestQueue_.clear();
    tunnelBatchActive_ = false;
    emitUiDataChanged();
}

QString ApplicationController::testProgressFromUi() const {
    if (latencyBatchActive_) return QStringLiteral("TCP %1 / %2").arg(latencyCompleted_).arg(latencyTotal_);
    if (tunnelBatchActive_) return QStringLiteral("Real test: %1 left").arg(tunnelTestQueue_.size() + 1);
    return {};
}

int ApplicationController::serverCountFromUi(const QString& profileId) const {
    const auto servers = profileRepository_->servers(QUuid(profileId));
    reportProfileReadError();
    if (!profileRepository_->lastError().isEmpty()) return 0;
    return servers.size();
}

void ApplicationController::setFavoriteFromUi(const QString& profileId, const QString& serverId, bool favorite) {
    Q_UNUSED(profileId);
    if (!profileRepository_->setFavorite(QUuid(serverId), favorite)) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    emit operationCompleted(true, favorite ? QStringLiteral("Server added to favorites")
                                           : QStringLiteral("Server removed from favorites"));
    emitUiDataChanged();
}

void ApplicationController::setServerPinnedFromUi(const QString& profileId, const QString& serverId, bool pinned) {
    const QUuid profileUuid(profileId);
    const QUuid serverUuid(serverId);
    if (profileUuid.isNull() || serverUuid.isNull()) {
        emit operationCompleted(false, QStringLiteral("A valid Profile and Server are required to change pin state."));
        return;
    }
    const auto servers = profileRepository_->servers(profileUuid);
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    const auto server = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& item) { return item.id == serverUuid; });
    if (server == servers.cend()) {
        emit operationCompleted(false, QStringLiteral("The Server does not belong to the selected Profile."));
        return;
    }
    if (!profileRepository_->setServerPinned(serverUuid, pinned)) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    emit operationCompleted(true, pinned ? QStringLiteral("Server pinned") : QStringLiteral("Server unpinned"));
    emitUiDataChanged();
}

void ApplicationController::reorderPinnedServersFromUi(const QString& profileId, const QStringList& orderedServerIds) {
    const QUuid profileUuid(profileId);
    if (profileUuid.isNull()) {
        emit operationCompleted(false, QStringLiteral("A valid Profile is required to reorder pinned Servers."));
        return;
    }
    QList<QUuid> orderedIds;
    orderedIds.reserve(orderedServerIds.size());
    for (const QString& value : orderedServerIds) {
        const QUuid id(value);
        if (id.isNull()) {
            emit operationCompleted(false, QStringLiteral("Pinned order contains an invalid Server ID."));
            return;
        }
        orderedIds.append(id);
    }
    if (!profileRepository_->reorderPinnedServers(profileUuid, orderedIds)) {
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    emit operationCompleted(true, QStringLiteral("Pinned Server order saved"));
    emitUiDataChanged();
}

// Deletes in one transaction; servers used by an Instance or a Chain are kept.
int ApplicationController::bulkRemove(const QString& profileId, const QList<QUuid>& ids) {
    QSet<QUuid> used;
    for (const auto& instance : instanceRepository_->all()) {
        used.insert(instance.serverId);
        for (const auto& hop : instance.chainServerIds) used.insert(hop);
    }
    QSet<QUuid> selected(ids.cbegin(), ids.cend());
    const auto profileServers = profileRepository_->servers(QUuid(profileId));
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, profileRepository_->lastError());
        return 0;
    }
    for (const auto& s : profileServers) {
        if (s.protocol != QStringLiteral("chain") || selected.contains(s.id)) continue;
        const auto hops = QJsonDocument::fromJson(s.settingsJson.toUtf8()).object().value(QStringLiteral("serverIds")).toArray();
        for (const auto& hop : hops) used.insert(QUuid(hop.toString()));
    }
    QList<QUuid> removable;
    for (const auto& id : ids) if (!used.contains(id)) removable.append(id);
    if (removable.isEmpty()) return 0;
    if (!profileRepository_->removeServers(removable)) {
        emit operationCompleted(false, profileRepository_->lastError());
        return 0;
    }
    emitUiDataChanged();
    return removable.size();
}

void ApplicationController::fetchInstanceStats(const QUuid& instanceId) {
    if (trafficReplies_.contains(instanceId)) return;
    auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) return;
    auto instance = instanceOpt.value();

    if (instance.coreType == CoreType::Tor) {
        TorControlClient* control = torControlClientFor(instanceId);
        if (!control->isBusy())
            control->requestTrafficStats(StoragePaths::torServiceDirectory());
        return;
    }

    QString apiUrl;
    if (instance.coreType == CoreType::SingBox) {
        if (singBoxApiSecrets_.contains(instanceId)) {
            apiUrl = QString("http://127.0.0.1:%1/traffic?secret=%2")
                .arg(instance.httpPort)
                .arg(singBoxApiSecrets_[instanceId]);
        }
    } else {
        apiUrl = QString("http://127.0.0.1:%1/debug/vars").arg(instance.socksPort + 20000);
    }

    if (apiUrl.isEmpty()) return;

    QNetworkAccessManager* manager = new QNetworkAccessManager(this);
    QNetworkRequest request{QUrl(apiUrl)};
    request.setHeader(QNetworkRequest::UserAgentHeader, "CoreDeck/1.0");
    request.setTransferTimeout(1500);

    QNetworkReply* reply = manager->get(request);
    trafficReplies_[instanceId] = reply;
    trafficBuffers_[instanceId].clear();

    connect(reply, &QNetworkReply::readyRead, this, [this, instanceId, reply]() {
        trafficBuffers_[instanceId].append(reply->readAll());
    });

    connect(reply, &QNetworkReply::finished, this, [this, instanceId, manager, reply]() {
        trafficReplies_.remove(instanceId);
        manager->deleteLater();
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            trafficStreamFailures_[instanceId]++;
            if (trafficStreamFailures_[instanceId] > 3) {
                trafficStreamFailures_[instanceId] = 0;
            }
            return;
        }

        trafficStreamFailures_[instanceId] = 0;
        QByteArray data = trafficBuffers_.take(instanceId);
        onStatsReady(instanceId, data);
    });
}

void ApplicationController::onStatsReady(const QUuid& instanceId, const QByteArray& data) {
    auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) return;
    auto instance = instanceOpt.value();

    QVariantMap parsed;
    if (instance.coreType == CoreType::SingBox) {
        auto sample = parseSingBoxTrafficSample(data);
        if (sample.valid) {
            parsed["up"] = sample.upload;
            parsed["down"] = sample.download;
        }
    } else {
        // Xray traffic format
        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(data, &error);
        if (error.error == QJsonParseError::NoError && doc.isObject()) {
            // Xray metrics: stats.outbound.proxy is the exit hop of the instance.
            const QJsonObject proxy = doc.object().value("stats").toObject().value("outbound").toObject().value("proxy").toObject();
            if (!proxy.isEmpty()) {
                parsed["up"] = proxy.value("uplink").toVariant().toULongLong();
                parsed["down"] = proxy.value("downlink").toVariant().toULongLong();
            }
        }
    }

    if (!parsed.isEmpty()) {
        quint64 up = parsed.value("up").toULongLong();
        quint64 down = parsed.value("down").toULongLong();

        trafficCounters_[instanceId] = {up, down};
        trafficCoreCounters_[instanceId] = {up, down};

        emit instanceTrafficUpdated(instanceId, up, down);
        emitUiDataChanged();
    }
}

QString ApplicationController::getBackupDirectory() const {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/CoreDeck/Backups";
}

bool ApplicationController::performBackup(const QString& filePath, QString* error) {
    if (!db_ || !db_->isOpen()) {
        if (error) *error = QStringLiteral("The application database is not available.");
        return false;
    }
    settings_->sync();
    if (!DatabaseBackupService::createSnapshot(db_->database(), filePath, error))
        return false;
    if (!DatabaseBackupService::createCompanionFiles(filePath, StoragePaths::dataDirectory(),
                                                      settings_->fileName(), error)) {
        QFile::remove(filePath);
        QDir(filePath + QStringLiteral(".files")).removeRecursively();
        return false;
    }
    return true;
}

bool ApplicationController::performRestore(const QString& filePath, QString* error) {
    const QFileInfo sourceInfo(filePath);
    if (!sourceInfo.exists() || !sourceInfo.isFile()) {
        if (error) *error = QStringLiteral("Backup file not found.");
        return false;
    }

    QString validationError;
    if (!DatabaseBackupService::verifySnapshot(sourceInfo.absoluteFilePath(), &validationError)) {
        if (error) *error = QStringLiteral("Backup validation failed: %1").arg(validationError);
        return false;
    }

    // Verify a real encrypted row in the selected backup before making a safety
    // snapshot or touching the live database. This path is intentionally read-only:
    // ensureCredentialKey() must never be used during restore.
    bool backupHasEncryptedCredentials = false;
    if (!DatabaseBackupService::hasEncryptedCredentialRows(sourceInfo.absoluteFilePath(),
                                                            &backupHasEncryptedCredentials, error))
        return false;
    if (backupHasEncryptedCredentials) {
        QString keyError;
        QByteArray key = loadCredentialKey(&keyError);
        if (key.size() != 32) {
            OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
            if (error) *error = QStringLiteral("This backup contains encrypted server credentials, but the OS credential key is unavailable. Restore on the machine (or user account) the backup was taken from. Cause: %1").arg(keyError);
            return false;
        }
        const bool keyMatches = DatabaseBackupService::verifyCredentialKeyForRestore(
            sourceInfo.absoluteFilePath(), key, error);
        OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
        if (!keyMatches)
            return false;
    }

    const QString dbPath = QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("coredeck.db"));
    if (sourceInfo.canonicalFilePath() == QFileInfo(dbPath).canonicalFilePath()) {
        if (error) *error = QStringLiteral("The selected file is the currently active database.");
        return false;
    }

    // A restore must never replace a database while any managed process can
    // still write state or logs. Ask the user to stop active instances first.
    if (instanceRegistry_) {
        for (const Instance& instance : instanceRepository_->all()) {
            const Instance* runtime = instanceRegistry_->find(instance.id);
            if (runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed) {
                if (error) *error = QStringLiteral("Stop all running Instances and retry the restore.");
                return false;
            }
        }
        if (const auto tor = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt) {
            const Instance* runtime = instanceRegistry_->find(tor->id);
            if (runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed) {
                if (error) *error = QStringLiteral("Stop the Tor service and retry the restore.");
                return false;
            }
        }
    }

    // Keep a consistent pre-restore snapshot for rollback and user recovery.
    const QString backupDirectory = getBackupDirectory();
    if (!QDir().mkpath(backupDirectory)) {
        if (error) *error = QStringLiteral("Cannot create the backup directory.");
        return false;
    }
    const QString safetyPath = QDir(backupDirectory).filePath(
        QStringLiteral("coredeck-pre-restore-%1.sqlite")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))));
    QString safetyError;
    if (!performBackup(safetyPath, &safetyError)) {
        if (error) *error = QStringLiteral("Could not create a safety backup: %1").arg(safetyError);
        return false;
    }

    const QString stagingPath = dbPath + QStringLiteral(".restore-staging-")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString rollbackPath = dbPath + QStringLiteral(".rollback-")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!QFile::copy(sourceInfo.absoluteFilePath(), stagingPath)) {
        if (error) *error = QStringLiteral("Could not stage the selected backup file.");
        return false;
    }

    // Validate the application schema before touching the active database.
    const QString checkConnectionName = QStringLiteral("coredeck-restore-schema-")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    bool schemaValid = false;
    QString schemaError;
    {
        QSqlDatabase check = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), checkConnectionName);
        check.setDatabaseName(stagingPath);
        check.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!check.open()) {
            schemaError = check.lastError().text();
        } else {
            schemaValid = true;
            const QStringList requiredTables{QStringLiteral("instances"), QStringLiteral("profiles"),
                QStringLiteral("servers"), QStringLiteral("subscriptions")};
            for (const QString& table : requiredTables) {
                QSqlQuery query(check);
                query.prepare(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name=:name"));
                query.bindValue(QStringLiteral(":name"), table);
                if (!query.exec() || !query.next()) {
                    schemaValid = false;
                    schemaError = QStringLiteral("Required table '%1' is missing.").arg(table);
                    break;
                }
            }
            check.close();
        }
        check = QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(checkConnectionName);
    if (!schemaValid) {
        QFile::remove(stagingPath);
        if (error) *error = QStringLiteral("Selected file is not a CoreDeck backup: %1").arg(schemaError);
        return false;
    }

    const auto reopenDatabase = [this](QString* reopenError) {
        db_ = std::make_unique<DatabaseConnection>(
            QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("coredeck.db")));
        if (!db_->isOpen()) {
            if (reopenError) *reopenError = db_->lastError();
            return false;
        }
        const QSqlDatabase sharedDatabase = db_->database();
        instanceRepository_ = std::make_unique<InstanceRepository>(sharedDatabase);
        profileRepository_ = std::make_unique<ProfileRepository>(sharedDatabase);
        torServiceRepository_ = std::make_unique<TorServiceRepository>(sharedDatabase);
        if (!instanceRepository_->isOpen() || !profileRepository_->isOpen() || !torServiceRepository_->isOpen()) {
            if (reopenError) *reopenError = QStringLiteral("One or more repositories could not be initialized.");
            return false;
        }
        if (!migrateLegacyTorInstances()) {
            if (reopenError) *reopenError = torServiceRepository_->lastError();
            return false;
        }
        instanceRegistry_ = std::make_unique<InstanceRegistry>();
        for (const Instance& instance : instanceRepository_->all()) {
            if (instance.coreType != CoreType::Tor)
                instanceRegistry_->add(instance);
        }
        if (const auto tor = torServiceRepository_->load())
            instanceRegistry_->add(torRuntimeAdapter(*tor));
        coreProcessManager_ = std::make_unique<CoreProcessManager>(this);
        return true;
    };

    // Drop every object holding the old SQLite connection before atomically
    // swapping files. The safety snapshot above remains available on disk.
    coreProcessManager_.reset();
    instanceRegistry_.reset();
    instanceConfigDirectories_.clear();
    profileRepository_.reset();
    instanceRepository_.reset();
    torServiceRepository_.reset();
    db_.reset();

    if (!QFile::rename(dbPath, rollbackPath)) {
        QFile::remove(stagingPath);
        QString reopenError;
        const bool reopened = reopenDatabase(&reopenError);
        if (error) *error = QStringLiteral("Cannot move the current database out of the way.%1")
            .arg(reopened ? QString() : QStringLiteral(" Reopening the original database also failed: ") + reopenError);
        return false;
    }
    if (!QFile::rename(stagingPath, dbPath)) {
        const bool restoredOriginalFile = QFile::rename(rollbackPath, dbPath);
        QFile::remove(stagingPath);
        QString reopenError;
        const bool reopenedOriginal = restoredOriginalFile && reopenDatabase(&reopenError);
        if (error) *error = QStringLiteral("Cannot install the selected backup file; original database rollback %1%2.")
            .arg(reopenedOriginal ? QStringLiteral("succeeded") : QStringLiteral("failed"),
                 reopenError.isEmpty() ? QString() : QStringLiteral(": ") + reopenError);
        return false;
    }

    QString reopenError;
    if (!reopenDatabase(&reopenError)) {
        coreProcessManager_.reset();
        instanceRegistry_.reset();
        profileRepository_.reset();
        instanceRepository_.reset();
        torServiceRepository_.reset();
        db_.reset();
        QFile::remove(dbPath);
        const bool rolledBack = QFile::rename(rollbackPath, dbPath);
        QString rollbackError;
        const bool reopenedOriginal = rolledBack && reopenDatabase(&rollbackError);
        if (error) {
            *error = QStringLiteral("Restored database could not be opened: %1. Original database rollback %2%3")
                .arg(reopenError, reopenedOriginal ? QStringLiteral("succeeded") : QStringLiteral("failed"),
                     rollbackError.isEmpty() ? QString() : QStringLiteral(": ") + rollbackError);
        }
        return false;
    }

    QString companionRestoreError;
    if (!DatabaseBackupService::restoreCompanionFiles(filePath, StoragePaths::dataDirectory(),
                                                       settings_->fileName(), &companionRestoreError)) {
        coreProcessManager_.reset();
        instanceRegistry_.reset();
        profileRepository_.reset();
        instanceRepository_.reset();
        torServiceRepository_.reset();
        db_.reset();
        QFile::remove(dbPath);
        const bool rolledBack = QFile::rename(rollbackPath, dbPath);
        QString rollbackError;
        const bool reopenedOriginal = rolledBack && reopenDatabase(&rollbackError);
        QString companionRollbackError;
        const bool restoredCompanions = DatabaseBackupService::restoreCompanionFiles(
            safetyPath, StoragePaths::dataDirectory(), settings_->fileName(), &companionRollbackError);
        settings_->sync();
        if (error) {
            *error = QStringLiteral("Backup companion restore failed: %1. Database rollback %2; companion rollback %3%4")
                .arg(companionRestoreError,
                     reopenedOriginal ? QStringLiteral("succeeded") : QStringLiteral("failed"),
                     restoredCompanions ? QStringLiteral("succeeded") : QStringLiteral("failed"),
                     rollbackError.isEmpty() ? QString() : QStringLiteral(": ") + rollbackError);
        }
        return false;
    }
    settings_->sync();

    QFile::remove(rollbackPath);
    activeProfileId_.clear();
    focusedInstanceId_.clear();
    settings_->sync();
    loadSettings();
    refreshModels();
    if (error) error->clear();
    return true;
}

// ========================================================================
} // namespace coredeck
