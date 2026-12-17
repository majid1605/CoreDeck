#include "ui/application_controller.h"
#include "application/instance_actions.h"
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
namespace {
void applyProfileNetworkDefaults(Instance& instance, const Profile& profile) {
    if (!profile.dnsJson.trimmed().isEmpty()) {
        const QJsonDocument dns = QJsonDocument::fromJson(profile.dnsJson.toUtf8());
        if (dns.isObject())
            instance.dnsJson = QString::fromUtf8(dns.toJson(QJsonDocument::Compact));
    }

    if (profile.routingRulesJson.trimmed().isEmpty())
        return;
    const QJsonDocument routingDocument = QJsonDocument::fromJson(profile.routingRulesJson.toUtf8());
    if (routingDocument.isArray()) {
        instance.routingRulesJson = QString::fromUtf8(routingDocument.toJson(QJsonDocument::Compact));
        return;
    }
    if (!routingDocument.isObject())
        return;

    const QJsonObject routing = routingDocument.object();
    const QJsonValue rules = routing.value(QStringLiteral("rules"));
    if (rules.isArray())
        instance.routingRulesJson = QString::fromUtf8(QJsonDocument(rules.toArray()).toJson(QJsonDocument::Compact));

    if (routing.value(QStringLiteral("domainStrategy")).isString()) {
        QJsonObject options = QJsonDocument::fromJson(instance.optionsJson.toUtf8()).object();
        options.insert(QStringLiteral("domainStrategy"), routing.value(QStringLiteral("domainStrategy")).toString());
        instance.optionsJson = QString::fromUtf8(QJsonDocument(options).toJson(QJsonDocument::Compact));
    }
}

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
    return protocols;
}

QVariantList ApplicationController::instances() const {
    return prepareInstancesModel();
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
    stopInstanceCore(service->id);
    emit operationCompleted(true, QStringLiteral("Tor service stopped."));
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

QVariantList ApplicationController::profiles() const {
    return prepareProfilesModel();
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

void ApplicationController::loadSettings() {
    const UiPreferences preferences = UiPreferences::load(*settings_);
    themeMode_ = preferences.themeMode;
    toolbarVisible_ = preferences.toolbarVisible;
    toolbarStyle_ = preferences.toolbarStyle;
    activeProfileId_ = preferences.activeProfileId;
    focusedInstanceId_ = preferences.focusedInstanceId;

    const auto availableProfiles = profileRepository_->profiles();
    const bool activeProfileExists = std::any_of(availableProfiles.cbegin(), availableProfiles.cend(),
        [&](const Profile& profile) { return profile.id.toString(QUuid::WithoutBraces) == activeProfileId_; });
    if (!activeProfileExists)
        activeProfileId_ = availableProfiles.isEmpty() ? QString() : availableProfiles.first().id.toString(QUuid::WithoutBraces);

    const auto availableInstances = instanceRepository_->all();
    const bool focusedInstanceExists = std::any_of(availableInstances.cbegin(), availableInstances.cend(),
        [&](const Instance& instance) { return instance.id.toString(QUuid::WithoutBraces) == focusedInstanceId_; });
    if (!focusedInstanceExists)
        focusedInstanceId_ = availableInstances.isEmpty() ? QString() : availableInstances.first().id.toString(QUuid::WithoutBraces);
}

void ApplicationController::saveSettings() {
    UiPreferences preferences;
    preferences.themeMode = themeMode_;
    preferences.toolbarVisible = toolbarVisible_;
    preferences.toolbarStyle = toolbarStyle_;
    preferences.activeProfileId = activeProfileId_;
    preferences.focusedInstanceId = focusedInstanceId_;
    preferences.save(*settings_);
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
    instance.profileId = activeProfileId_.isEmpty() ? QUuid() : QUuid(activeProfileId_);
    if (!instance.profileId.isNull()) {
        const auto existing = instanceRepository_->all();
        const bool profileAlreadyAssigned = std::any_of(existing.cbegin(), existing.cend(),
            [&](const Instance& current) { return current.profileId == instance.profileId; });
        if (profileAlreadyAssigned) instance.profileId = QUuid();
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

    if (saveManagedInstance(instance)) {
        instanceRegistry_->add(instance);
        emit operationCompleted(true, "Instance created");
        emitUiDataChanged();
    } else {
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, "Failed to create instance");
    }
}

QString ApplicationController::createInstanceWithSettings(const QString& name, const QString& coreType, int socksPort, int httpPort, const QString& profileId, const QString& serverId, int logLevel, bool autoStart) {
    if (coreType.compare(QStringLiteral("tor"), Qt::CaseInsensitive) == 0) {
        emit operationCompleted(false, QStringLiteral("Tor is a standalone service. Open the Tor page to configure it."));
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
    
    instance.coreType = coreType == QStringLiteral("xray") ? CoreType::Xray
        : (coreType == QStringLiteral("external") ? CoreType::External : CoreType::SingBox);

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
        if (selectedServer == profileServers.cend()) {
            emit operationCompleted(false, QStringLiteral("Selected Server does not belong to the assigned Profile"));
            return {};
        }
        const auto resolution = resolveChainServers(profileServers, *selectedServer);
        if (!resolution.ok()) {
            emit operationCompleted(false, QStringLiteral("Selected Server/Chain is not usable: %1").arg(resolution.error));
            return {};
        }
        instance.serverId = serverUuid;
        instance.chainServerIds.clear();
    }

    // Validate and reserve ports
    const bool automaticPorts = socksPort <= 0 && httpPort <= 0;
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
    
    if (saveManagedInstance(instance)) {
        instanceRegistry_->add(instance);
        emit operationCompleted(true, QStringLiteral("Instance created"));
        emitUiDataChanged();
    } else {
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Failed to create instance: %1").arg(instanceRepository_->lastError()));
        return {};
    }
    return instance.id.toString(QUuid::WithoutBraces);
}

void ApplicationController::editInstance(const QUuid& instanceId) {
    // This will be handled by QML dialog - just emit signal for now
    // The actual editing happens via setSetting or dedicated methods
    Q_UNUSED(instanceId);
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
    for (const Profile& profile : profileRepository_->profiles()) {
        for (const Server& server : profileRepository_->servers(profile.id)) {
            QJsonParseError parseError;
            const QJsonDocument settings = QJsonDocument::fromJson(server.settingsJson.toUtf8(), &parseError);
            if (parseError.error == QJsonParseError::NoError && settings.isObject()
                && QUuid(settings.object().value(QStringLiteral("coreDeckInstanceId")).toString()) == instanceId)
                dependentNames.append(QStringLiteral("%1 (Profile: %2)").arg(server.name, profile.name));
        }
    }
    for (const Instance& candidate : instanceRepository_->all()) {
        if (candidate.id == instanceId || candidate.profileId.isNull() || candidate.serverId.isNull())
            continue;
        const auto dependencies = collectServerInstanceDependencies(
            profileRepository_->servers(candidate.profileId), candidate);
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

    if (saveManagedInstance(instance)) {
        instanceRegistry_->add(instance);
        emit operationCompleted(true, "Instance duplicated");
        emitUiDataChanged();
    } else {
        PortAllocator::release(instance.socksPort);
        PortAllocator::release(instance.httpPort);
        PortAllocator::release(static_cast<quint16>(instance.socksPort + 20000));
        emit operationCompleted(false, "Failed to duplicate instance");
    }
}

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
        emit operationCompleted(false, "Instance cannot be stopped in current state");
        return;
    }

    stopInstanceCore(instanceId);
    emit operationCompleted(true, "Instance stopped");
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
    auto instances = instanceRepository_->all();
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (regInstance && instanceActions::canStop(regInstance->state)) {
            stopInstanceCore(instance.id);
        }
    }
    emit operationCompleted(true, "Stopping all instances");
}

QVariantMap ApplicationController::getInstanceDetails(const QUuid& instanceId) const {
    auto instanceOpt = findManagedInstance(instanceId);
    if (!instanceOpt.has_value()) {
        return {};
    }
    return prepareInstanceMap(instanceOpt.value());
}

// Profile Management

void ApplicationController::addProfile() {
    Profile profile;
    profile.id = QUuid::createUuid();
    profile.name = generateUniqueProfileName("Profile");

    if (profileRepository_->saveProfile(profile)) {
        if (activeProfileId_.isEmpty()) {
            setActiveProfileId(profile.id.toString(QUuid::WithoutBraces));
        }
        emit operationCompleted(true, "Profile created");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to create profile");
    }
}

void ApplicationController::editProfile(const QString& profileId) {
    // Handled by QML dialog
    Q_UNUSED(profileId);
}

void ApplicationController::removeProfile(const QString& profileId) {
    const QUuid profileUuid(profileId);
    if (profileUuid.isNull()) {
        emit operationCompleted(false, QStringLiteral("Invalid Profile identifier"));
        return;
    }
    const auto profiles = profileRepository_->profiles();
    const auto profileIt = std::find_if(profiles.cbegin(), profiles.cend(),
        [&](const Profile& profile) { return profile.id == profileUuid; });
    if (profileIt == profiles.cend()) {
        emit operationCompleted(false, QStringLiteral("Profile not found"));
        return;
    }

    QList<Instance> affectedInstances;
    for (const auto& instance : instanceRepository_->all()) {
        if (instance.profileId != profileUuid) continue;
        const Instance* registered = instanceRegistry_->find(instance.id);
        if (registered && registered->state != InstanceState::Stopped && registered->state != InstanceState::Failed) {
            emit operationCompleted(false, QStringLiteral("Stop all Instances using this Profile before removing it"));
            return;
        }
        affectedInstances.append(instance);
    }

    QList<Instance> detachedInstances;
    for (const auto& original : affectedInstances) {
        Instance detached = original;
        detached.profileId = QUuid();
        detached.serverId = QUuid();
        detached.chainServerIds.clear();
        detached.autoStart = false;
        if (!saveManagedInstance(detached)) {
            for (const auto& restore : detachedInstances) saveManagedInstance(restore);
            emit operationCompleted(false, QStringLiteral("Failed to detach Instances from the Profile"));
            return;
        }
        detachedInstances.append(original);
    }

    if (!profileRepository_->removeProfile(profileUuid)) {
        for (const auto& restore : detachedInstances) saveManagedInstance(restore);
        emit operationCompleted(false, QStringLiteral("Failed to remove Profile"));
        return;
    }
    if (activeProfileId_ == profileId) {
        const auto remainingProfiles = profileRepository_->profiles();
        setActiveProfileId(remainingProfiles.isEmpty() ? QString()
            : remainingProfiles.first().id.toString(QUuid::WithoutBraces));
    }
    emit operationCompleted(true, QStringLiteral("Profile removed; linked Instances were kept unassigned"));
    emitUiDataChanged();
}
void ApplicationController::duplicateProfile(const QString& profileId) {
    const QUuid profileUuid(profileId);
    const auto profiles = profileRepository_->profiles();
    const auto profileIt = std::find_if(profiles.cbegin(), profiles.cend(),
        [&](const Profile& profile) { return profile.id == profileUuid; });
    if (profileIt == profiles.cend()) {
        emit operationCompleted(false, QStringLiteral("Profile not found"));
        return;
    }

    Profile newProfile = *profileIt;
    newProfile.id = QUuid::createUuid();
    newProfile.name = generateUniqueProfileName(profileIt->name + QStringLiteral(" (copy)"));
    if (!profileRepository_->saveProfile(newProfile)) {
        emit operationCompleted(false, QStringLiteral("Failed to create duplicate Profile"));
        return;
    }

    const auto rollback = [this, &newProfile]() { profileRepository_->removeProfile(newProfile.id); };
    QHash<QUuid, QUuid> subscriptionIds;
    for (const auto& subscription : profileRepository_->subscriptions(profileUuid)) {
        Subscription copy = subscription;
        copy.id = QUuid::createUuid();
        copy.profileId = newProfile.id;
        if (!profileRepository_->saveSubscription(copy)) {
            rollback();
            emit operationCompleted(false, QStringLiteral("Failed to duplicate Profile subscriptions"));
            return;
        }
        subscriptionIds.insert(subscription.id, copy.id);
    }

    const auto servers = profileRepository_->servers(profileUuid);
    QHash<QUuid, QUuid> serverIds;
    for (const auto& server : servers) serverIds.insert(server.id, QUuid::createUuid());
    for (const auto& server : servers) {
        Server copy = server;
        copy.id = serverIds.value(server.id);
        copy.profileId = newProfile.id;
        if (!copy.subscriptionId.isNull()) {
            if (subscriptionIds.contains(copy.subscriptionId)) copy.subscriptionId = subscriptionIds.value(copy.subscriptionId);
            else copy.subscriptionId = QUuid();
        }
        if (!copy.settingsJson.trimmed().isEmpty()) {
            QJsonParseError parseError;
            const QJsonDocument settingsDocument = QJsonDocument::fromJson(copy.settingsJson.toUtf8(), &parseError);
            if (parseError.error != QJsonParseError::NoError || !settingsDocument.isObject()) {
                rollback();
                emit operationCompleted(false, QStringLiteral("Cannot duplicate Profile: a server has invalid settings JSON"));
                return;
            }
            QJsonObject settings = settingsDocument.object();
            const auto remapArray = [&](const QString& key) {
                if (!settings.contains(key)) return true;
                if (!settings.value(key).isArray()) return false;
                QJsonArray remapped;
                for (const auto& value : settings.value(key).toArray()) {
                    const QUuid oldId(value.toString());
                    if (oldId.isNull() || !serverIds.contains(oldId)) return false;
                    remapped.append(serverIds.value(oldId).toString(QUuid::WithoutBraces));
                }
                settings.insert(key, remapped);
                return true;
            };
            if (!remapArray(QStringLiteral("serverIds"))
                || !remapArray(QStringLiteral("chainServerIds"))
                || !remapArray(QStringLiteral("dialerServerIds"))) {
                rollback();
                emit operationCompleted(false, QStringLiteral("Cannot duplicate Profile: a Chain references a missing server"));
                return;
            }
            for (const QString& key : {QStringLiteral("dialerServerId"), QStringLiteral("chainServerId")}) {
                if (!settings.value(key).isString()) continue;
                const QUuid oldId(settings.value(key).toString());
                if (!oldId.isNull() && !serverIds.contains(oldId)) {
                    rollback();
                    emit operationCompleted(false, QStringLiteral("Cannot duplicate Profile: a dialer references a missing server"));
                    return;
                }
                if (!oldId.isNull()) settings.insert(key, serverIds.value(oldId).toString(QUuid::WithoutBraces));
            }
            copy.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
        }
        if (!profileRepository_->saveServer(copy)) {
            rollback();
            emit operationCompleted(false, QStringLiteral("Failed to duplicate Profile servers"));
            return;
        }
    }

    emit operationCompleted(true, QStringLiteral("Profile duplicated with its servers and Chain references"));
    emitUiDataChanged();
}
void ApplicationController::renameProfile(const QString& profileId, const QString& newName) {
    QUuid profileUuid(profileId);
    auto profiles = profileRepository_->profiles();
    Profile profile;
    for (const auto& p : profiles) {
        if (p.id == profileUuid) {
            profile = p;
            break;
        }
    }
    if (profile.id.isNull()) {
        emit operationCompleted(false, "Profile not found");
        return;
    }

    profile.name = newName;

    if (profileRepository_->saveProfile(profile)) {
        emit operationCompleted(true, "Profile renamed");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to rename profile");
    }
}

QVariantMap ApplicationController::getProfileDetails(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto profiles = profileRepository_->profiles();
    for (const auto& p : profiles) {
        if (p.id == profileUuid) {
            return prepareProfileMap(p);
        }
    }
    return {};
}

// Server Management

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

void ApplicationController::editServer(const QString& profileId, const QString& serverId) {
    // Handled by QML dialog
    Q_UNUSED(profileId);
    Q_UNUSED(serverId);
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
        if (changed) saveManagedInstance(instance);
    }

    emit operationCompleted(true, QStringLiteral("Server removed"));
    emitUiDataChanged();
}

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

void ApplicationController::runServerProbe(const QString& profileId, const QString& serverId, bool speedTest, std::function<void()> completion) {
    const QUuid profileUuid(profileId);
    const auto servers = profileRepository_->servers(profileUuid);
    const auto found = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& item) { return item.id.toString(QUuid::WithoutBraces) == serverId; });
    if (found == servers.cend()) {
        emit operationCompleted(false, QStringLiteral("Server not found"));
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
        emit operationCompleted(false, QStringLiteral("Unable to resolve server for testing: %1").arg(resolution.error));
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
    Instance testInstance;
    testInstance.id = QUuid::createUuid();
    testInstance.name = QStringLiteral("Server test · %1").arg(server.name);
    testInstance.profileId = profileUuid;
    testInstance.coreType = requiresSingBox ? CoreType::SingBox : CoreType::Xray;
    PortAllocator allocator;
    const auto testPorts = allocator.findAvailable(allManagedInstances());
    if (!testPorts.has_value()) {
        emit operationCompleted(false, QStringLiteral("Unable to allocate temporary proxy ports"));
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
        emit operationCompleted(false, QStringLiteral("Unable to create a temporary config directory"));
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
            emit operationCompleted(false, QStringLiteral("Sing-box config error: %1").arg(result.error));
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
            emit operationCompleted(false, QStringLiteral("Xray config error: %1").arg(result.error));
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
        emit operationCompleted(false, QStringLiteral("Required core executable is missing or not executable"));
        if (completion) completion();
        return;
    }

    QFile configFile(tempDir->filePath(QStringLiteral("config.json")));
    if (!configFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        PortAllocator::release(testInstance.socksPort);
        PortAllocator::release(testInstance.httpPort);
        PortAllocator::release(static_cast<quint16>(testInstance.socksPort + 20000));
        emit operationCompleted(false, QStringLiteral("Unable to write temporary core config"));
        if (completion) completion();
        return;
    }
    configFile.write(configJson.toUtf8());
    configFile.close();

    auto* network = new QNetworkAccessManager(this);
    network->setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), testInstance.socksPort));
    const auto cleanupState = QSharedPointer<bool>::create(false);
    const auto requestState = QSharedPointer<bool>::create(false);
    const auto saveResult = [this, server, speedTest](bool success, const QString& result, qint64 elapsedMs, qint64 bytes) {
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
        emit operationCompleted(success, storedResult);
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
    const auto beginConnectivityCheck = [this, network, testInstance, serverId, saveResult, cleanup, requestState, cleanupState, speedTest]() {
        if (*requestState || *cleanupState) return;
        *requestState = true;
        QTimer::singleShot(450, this, [network, serverId, saveResult, cleanup, cleanupState, speedTest]() {
            if (*cleanupState) return;
            QNetworkRequest request(QUrl(speedTest
                ? QStringLiteral("https://speed.cloudflare.com/__down?bytes=5000000")
                : QStringLiteral("https://cp.cloudflare.com/generate_204")));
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
        emit operationCompleted(false, QStringLiteral("Unable to start temporary core process"));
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
    for (const auto& server : profileRepository_->servers(QUuid(profileId))) {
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

QVariantList ApplicationController::getProfileServers(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    QVariantList result;
    for (const auto& server : servers) {
        result.append(prepareServerMap(server));
    }
    return result;
}

QVariantMap ApplicationController::getServerDetails(const QString& profileId, const QString& serverId) const {
    QUuid profileUuid(profileId);
    auto servers = profileRepository_->servers(profileUuid);
    for (const auto& server : servers) {
        if (server.id.toString(QUuid::WithoutBraces) == serverId) {
            return prepareServerMap(server);
        }
    }
    return {};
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

void ApplicationController::editSubscription(const QString& profileId, const QString& subscriptionId) {
    Q_UNUSED(profileId);
    Q_UNUSED(subscriptionId);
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
    QNetworkAccessManager* manager = new QNetworkAccessManager(this);
    QNetworkRequest request{QUrl(sub.url)};
    request.setHeader(QNetworkRequest::UserAgentHeader, "CoreDeck/1.0");

    QNetworkReply* reply = manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, manager, profileId, subscriptionId, sub]() mutable {
        reply->deleteLater();
        manager->deleteLater();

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

QVariantList ApplicationController::getProfileSubscriptions(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto subs = profileRepository_->subscriptions(profileUuid);
    QVariantList result;
    for (const auto& sub : subs) {
        result.append(prepareSubscriptionMap(sub));
    }
    return result;
}

// Chain Builder

void ApplicationController::buildChain(const QString& profileId) {
    // This opens the chain builder dialog in QML
    Q_UNUSED(profileId);
    emit operationCompleted(true, "Chain builder opened");
}

void ApplicationController::editRawConfig(const QUuid& instanceId) {
    // This opens the raw config editor in QML
    Q_UNUSED(instanceId);
    emit operationCompleted(true, "Raw config editor opened");
}

void ApplicationController::editDnsRouting(const QUuid& instanceId) {
    // This opens the DNS/Routing editor in QML
    Q_UNUSED(instanceId);
    emit operationCompleted(true, "DNS/Routing editor opened");
}

// Backup/Restore

void ApplicationController::backupData() {
    QString dir = getBackupDirectory();
    QDir().mkpath(dir);

    QString fileName = QString("coredeck-backup-%1.sqlite").arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz"));
    QString filePath = QDir(dir).filePath(fileName);

    QString error;
    if (performBackup(filePath, &error)) {
        emit operationCompleted(true, "Backup saved to " + filePath);
    } else {
        emit operationCompleted(false, "Backup failed: " + error);
    }
}

void ApplicationController::restoreData() {
    // Emit signal for QML to show the restore file dialog
    emit restoreRequested();
}

bool ApplicationController::restoreDataFromFile(const QString& filePath) {
    if (filePath.isEmpty()) {
        emit operationCompleted(false, "No backup file selected");
        return false;
    }

    QString error;
    if (performRestore(filePath, &error)) {
        emit operationCompleted(true, "Backup restored successfully from " + filePath);
        return true;
    } else {
        emit operationCompleted(false, "Restore failed: " + error);
        return false;
    }
}

// Core Management

void ApplicationController::installCore(int coreType) {
    const QString destinationDir = coreType == 2
        ? QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores/tor"))
        : QFileInfo(getManagedCorePath(coreType)).absolutePath();
    if (!QDir().mkpath(destinationDir)) {
        emit operationCompleted(false, QStringLiteral("Cannot create the managed core directory."));
        return;
    }
    QString installedVersion;
    QString error;
    bool success = false;
    if (coreType == 2)
        success = CoreReleaseManager::installTorExpertBundle(destinationDir, &installedVersion, &error);
    else if (coreType == 0 || coreType == 1)
        success = CoreReleaseManager::installLatest(static_cast<CoreType>(coreType), destinationDir, &installedVersion, &error);
    else
        error = QStringLiteral("Unsupported core type.");
    if (success) {
        if (coreType == 2) {
            settings_->setValue(QStringLiteral("cores/torInstalledVersion"), installedVersion);
            settings_->setValue(QStringLiteral("cores/torVersion"), installedVersion);
            // The managed Tor bundle owns its transports; do not retain paths
            // from an older manually configured installation.
            for (const QString& key : {
                     QStringLiteral("lyrebird"), QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                     QStringLiteral("webtunnel"), QStringLiteral("meek_lite"),
                     QStringLiteral("conjure"), QStringLiteral("dnstt")}) {
                settings_->remove(QStringLiteral("cores/torTransportPaths/") + key);
                settings_->remove(QStringLiteral("cores/torTransportVersions/") + key);
            }
            settings_->remove(QStringLiteral("cores/torPath"));
#ifdef Q_OS_WIN
            const QString transportSuffix = QStringLiteral(".exe");
#else
            const QString transportSuffix;
#endif
            const QString transportDirectory = QDir(destinationDir).filePath(QStringLiteral("pluggable_transports"));
            auto readTransportVersion = [&](const QString& executableName) {
                const QString executable = QDir(transportDirectory).filePath(executableName + transportSuffix);
                if (!QFileInfo(executable).isFile()) return QString();
                QProcess probe;
                probe.setProgram(executable);
                probe.setArguments({QStringLiteral("--version")});
                probe.setWorkingDirectory(destinationDir);
                QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
#ifndef Q_OS_WIN
                QStringList loaderPaths{destinationDir};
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
            settings_->setValue(QStringLiteral("cores/torTransportVersions/lyrebird"), readTransportVersion(QStringLiteral("lyrebird")));
            settings_->setValue(QStringLiteral("cores/torTransportVersions/conjure"), readTransportVersion(QStringLiteral("conjure-client")));
            settings_->setValue(QStringLiteral("cores/torTransportVersions/dnstt"), readTransportVersion(QStringLiteral("dnstt-client")));
            settings_->sync();
        }
        emit operationCompleted(true, QStringLiteral("Core/dependencies installed: %1").arg(installedVersion));
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, QStringLiteral("Core installation failed: ") + error);
    }
}

QVariantMap ApplicationController::getCoreStatus() const {
    QVariantMap status;
    QString xrayPath = StoragePaths::dataDirectory() + "/cores/xray";
    QString singBoxPath = StoragePaths::dataDirectory() + "/cores/sing-box";

#ifdef Q_OS_WIN
    xrayPath += ".exe";
    singBoxPath += ".exe";
#endif

    xrayPath = getManagedCorePath(0);
    singBoxPath = getManagedCorePath(1);
    const QString torPath = getManagedCorePath(2);
    status["xrayInstalled"] = isCoreInstalled(0);
    status["singBoxInstalled"] = isCoreInstalled(1);
    status["torInstalled"] = isCoreInstalled(2);
    status["xrayPath"] = xrayPath;
    status["singBoxPath"] = singBoxPath;
    status["torPath"] = torPath;
    status["torVersion"] = settings_->value(QStringLiteral("cores/torVersion"),
        settings_->value(QStringLiteral("cores/torInstalledVersion"), QStringLiteral("Unknown"))).toString();
    status["lyrebirdVersion"] = settings_->value(QStringLiteral("cores/torTransportVersions/lyrebird"), QString()).toString();
    status["conjureVersion"] = settings_->value(QStringLiteral("cores/torTransportVersions/conjure"), QString()).toString();
    status["dnsttVersion"] = settings_->value(QStringLiteral("cores/torTransportVersions/dnstt"), QString()).toString();
    QVariantMap torTransports;
    const QString configuredTorPath = getManagedCorePath(2);
    const QDir torBundleDirectory = QFileInfo(configuredTorPath).absoluteDir();
    const QDir transportDir = torBundleDirectory.filePath(QStringLiteral("pluggable_transports"));
    const QDir managedTransportDir(QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores/tor/transports")));
    auto resolveTransport = [&](const QString& key, const QStringList& candidates) {
        QString found = settings_->value(QStringLiteral("cores/torTransportPaths/") + key).toString().trimmed();
        if (!found.isEmpty() && (!QFileInfo(found).isFile()
#ifndef Q_OS_WIN
            || !QFileInfo(found).isExecutable()
#endif
            )) found.clear();
        for (const QString& candidate : candidates) {
            if (!found.isEmpty()) break;
#ifdef Q_OS_WIN
            const QString executable = candidate + QStringLiteral(".exe");
#else
            const QString executable = candidate;
#endif
            const QStringList paths{transportDir.filePath(executable), managedTransportDir.filePath(executable)};
            for (const QString& path : paths) {
                if (QFileInfo(path).isFile() && QFileInfo(path).isExecutable()) { found = path; break; }
            }
        }
        return found;
    };
    QString lyrebirdPath = settings_->value(QStringLiteral("cores/torTransportPaths/lyrebird")).toString().trimmed();
    if (!lyrebirdPath.isEmpty() && (!QFileInfo(lyrebirdPath).isFile()
#ifndef Q_OS_WIN
        || !QFileInfo(lyrebirdPath).isExecutable()
#endif
        )) lyrebirdPath.clear();
    if (lyrebirdPath.isEmpty()) {
        for (const QString& legacy : {QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                                      QStringLiteral("webtunnel"), QStringLiteral("meek_lite")}) {
            lyrebirdPath = settings_->value(QStringLiteral("cores/torTransportPaths/") + legacy).toString().trimmed();
            if (!lyrebirdPath.isEmpty()) break;
        }
    }
    if (lyrebirdPath.isEmpty()) {
#ifdef Q_OS_WIN
        const QString lyrebirdName = QStringLiteral("lyrebird.exe");
#else
        const QString lyrebirdName = QStringLiteral("lyrebird");
#endif
        for (const QString& path : {transportDir.filePath(lyrebirdName), managedTransportDir.filePath(lyrebirdName)}) {
            if (QFileInfo(path).isFile() && QFileInfo(path).isExecutable()) { lyrebirdPath = path; break; }
        }
    }
    torTransports.insert(QStringLiteral("lyrebird"), lyrebirdPath);
    for (const QString& protocol : {QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                                    QStringLiteral("webtunnel"), QStringLiteral("meek_lite")})
        torTransports.insert(protocol, lyrebirdPath);
    torTransports.insert(QStringLiteral("conjure"), resolveTransport(QStringLiteral("conjure"), {QStringLiteral("conjure-client")}));
    torTransports.insert(QStringLiteral("dnstt"), resolveTransport(QStringLiteral("dnstt"), {QStringLiteral("dnstt-client")}));
    status["torTransports"] = torTransports;
    status["torEnabledTransports"] = settings_->value(QStringLiteral("cores/torEnabledTransports"),
        QStringList{QStringLiteral("obfs4"), QStringLiteral("snowflake"), QStringLiteral("webtunnel"),
                    QStringLiteral("meek_lite"), QStringLiteral("conjure"), QStringLiteral("dnstt")}).toStringList();
    return status;
}

// Logs

static QString readLastLinesFromFile(const QString& filePath, int maxLines) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    
    QStringList lines;
    QTextStream in(&file);
    while (!in.atEnd()) {
        lines.append(in.readLine());
        if (lines.size() > maxLines) {
            lines.removeFirst();
        }
    }
    return lines.join("\n");
}

QString ApplicationController::getInstanceLogs(const QUuid& instanceId, int maxLines) const {
    const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
    const QString base = service && service->id == instanceId
        ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(instanceId);
    return readLastLinesFromFile(base + "/logs/core.log", maxLines);
}

QString ApplicationController::getAccessLogs(const QUuid& instanceId, int maxLines) const {
    const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
    const QString base = service && service->id == instanceId
        ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(instanceId);
    return readLastLinesFromFile(base + "/logs/access.log", maxLines);
}

QString ApplicationController::getAppLogs(int maxLines) const {
    QString logPath = StoragePaths::dataDirectory() + "/logs/app.log";
    return readLastLinesFromFile(logPath, maxLines);
}

// Settings

QVariantMap ApplicationController::getSettings() const {
    QVariantMap settings;
    settings["themeMode"] = themeMode_;
    settings["toolbarVisible"] = toolbarVisible_;
    settings["toolbarStyle"] = toolbarStyle_;
    settings["activeProfileId"] = activeProfileId_;
    return settings;
}

void ApplicationController::setSetting(const QString& key, const QVariant& value) {
    settings_->setValue(key, value);

    if (key == "ui/themeMode") {
        setThemeMode(value.toInt());
    } else if (key == "ui/toolbarVisible") {
        setToolbarVisible(value.toBool());
    } else if (key == "ui/toolbarStyle") {
        setToolbarStyle(value.toInt());
    } else if (key == "activeProfileId") {
        setActiveProfileId(value.toString());
    }
}

// Traffic/Statistics

QVariantList ApplicationController::getTrafficData() const {
    QVariantList result;
    auto instances = instanceRepository_->all();

    for (const auto& instance : instances) {
        QVariantMap map;
        map["instanceId"] = instance.id.toString(QUuid::WithoutBraces);
        map["instanceName"] = instance.name;
        map["uploadTotal"] = trafficCounters_.value(instance.id).first;
        map["downloadTotal"] = trafficCounters_.value(instance.id).second;
        map["uploadCore"] = trafficCoreCounters_.value(instance.id).first;
        map["downloadCore"] = trafficCoreCounters_.value(instance.id).second;
        result.append(map);
    }
    return result;
}

void ApplicationController::refreshTrafficData() {
    auto instances = instanceRepository_->all();
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (regInstance && regInstance->state == InstanceState::Running) {
            fetchInstanceStats(instance.id);
        }
    }
    if (torServiceRepository_) {
        const auto service = torServiceRepository_->load();
        const Instance* runtime = service && instanceRegistry_ ? instanceRegistry_->find(service->id) : nullptr;
        if (service && runtime && runtime->state == InstanceState::Running) {
            TorControlClient* control = torControlClientFor(service->id);
            if (!control->isBusy()) control->requestTrafficStats(StoragePaths::torServiceDirectory());
        }
    }
}

// Utility

QString ApplicationController::getVersion() const {
    return QCoreApplication::applicationVersion();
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

static void appendCoreLog(const QUuid& instanceId, const QString& message, bool torService = false) {
    const QString base = torService ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(instanceId);
    const QString dir = base + QStringLiteral("/logs");
    QDir().mkpath(dir);
    QFile file(dir + QStringLiteral("/core.log"));
    if (file.size() > 2 * 1024 * 1024) file.remove();
    if (file.open(QIODevice::WriteOnly | QIODevice::Append))
        file.write(message.endsWith('\n') ? message.toUtf8() : message.toUtf8() + '\n');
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
    stopDependentInstances(instanceId);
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
    stopDependentInstances(instanceId);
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
    if (torServiceRepository_) {
        const auto service = torServiceRepository_->load();
        if (service && service->id == instanceId) return torRuntimeAdapter(*service);
    }
    return instanceRepository_ ? instanceRepository_->find(instanceId) : std::nullopt;
}

QList<Instance> ApplicationController::allManagedInstances() const {
    QList<Instance> result = instanceRepository_ ? instanceRepository_->all() : QList<Instance>{};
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
                for (Server server : profileRepository_->servers(profile.id)) {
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

QVariantList ApplicationController::prepareInstancesModel() const {
    QVariantList result;
    const auto instances = instanceRepository_->all();

    for (const auto& instance : instances) {
        if (instance.coreType == CoreType::Tor) continue;
        result.append(prepareInstanceMap(instance));
    }
    return result;
}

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
    for (const auto& sub : subs) {
        result.append(prepareSubscriptionMap(sub));
    }
    return result;
}

QVariantMap ApplicationController::prepareInstanceMap(const Instance& instance) const {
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
    map["profileName"] = getProfileName(instance.profileId.toString(QUuid::WithoutBraces));
    const QVariantMap selectedServer = getServerDetails(
        instance.profileId.toString(QUuid::WithoutBraces), instance.serverId.toString(QUuid::WithoutBraces));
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

QVariantMap ApplicationController::prepareSubscriptionMap(const Subscription& sub) const {
    QVariantMap map;
    map["id"] = sub.id.toString(QUuid::WithoutBraces);
    map["profileId"] = sub.profileId.toString(QUuid::WithoutBraces);
    map["name"] = sub.name;
    map["url"] = sub.url;
    map["enabled"] = sub.enabled;
    map["lastRefresh"] = sub.lastUpdatedUtc;
    map["refreshInterval"] = sub.updateIntervalMinutes;
    // Get server count from repository
    QUuid profileUuid(sub.profileId);
    map["serverCount"] = profileRepository_->servers(profileUuid).size();
    map["inFlight"] = false;
    return map;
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
    QHash<QUuid, QList<QUuid>> dependencyMap;
    QHash<QUuid, QString> dependencyErrors;
    for (const Instance& candidate : allInstances) {
        if (candidate.profileId.isNull() || candidate.serverId.isNull()) continue;
        const auto collected = collectServerInstanceDependencies(
            profileRepository_->servers(candidate.profileId), candidate);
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
        if (dependency->coreType != CoreType::Tor && dependency->rawConfig.trimmed().isEmpty()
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

        if (pendingDependencyStarts_.contains(instanceId))
            return;
        pendingDependencyStarts_.insert(instanceId);

        connect(this, &ApplicationController::instanceStateChanged, this,
            [this, instanceId, dependencyId](const QUuid& changedId, int stateCode) {
                if (changedId != dependencyId || !pendingDependencyStarts_.contains(instanceId))
                    return;
                const auto dependencyInstance = findManagedInstance(dependencyId);
                if (stateCode == static_cast<int>(InstanceState::Failed)
                    || stateCode == static_cast<int>(InstanceState::Stopped)) {
                    pendingDependencyStarts_.remove(instanceId);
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
                startInstanceCore(instanceId);
            });
        connect(this, &ApplicationController::torBootstrapChanged, this,
            [this, instanceId, dependencyId](const QUuid& changedId, int percent) {
                if (changedId != dependencyId || percent < 100
                    || !pendingDependencyStarts_.contains(instanceId))
                    return;
                pendingDependencyStarts_.remove(instanceId);
                startInstanceCore(instanceId);
            });

        if (dependencyState != InstanceState::Starting
            && dependencyState != InstanceState::Running)
            startInstanceCore(dependencyId);

        QTimer::singleShot(90000, this, [this, instanceId, dependencyId] {
            if (!pendingDependencyStarts_.remove(instanceId)) return;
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

    if (instance.coreType != CoreType::Xray && instance.coreType != CoreType::SingBox) {
        emit operationCompleted(false, QStringLiteral("This Instance has no supported managed Core selected"));
        return;
    }

    QList<Server> selectedServers;
    if (instance.rawConfig.trimmed().isEmpty()) {
        const auto resolution = resolveInstanceServers(profileRepository_->servers(instance.profileId), instance, materializeInstanceSocks);
        if (!resolution.ok()) {
            emit operationCompleted(false, QStringLiteral("Unable to resolve the selected server: %1").arg(resolution.error));
            return;
        }
        selectedServers = resolution.servers;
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
        QJsonParseError parseError;
        const QJsonDocument rawDocument = QJsonDocument::fromJson(config.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !rawDocument.isObject()) {
            emit operationCompleted(false, QStringLiteral("The custom configuration is not valid JSON"));
            return;
        }
    }

    if (config.trimmed().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Select a Profile and server or provide a raw JSON config"));
        return;
    }

    QString executablePath;
    QStringList arguments;
    if (instance.coreType == CoreType::Xray) {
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
            emit operationCompleted(false, QStringLiteral("sing-box executable not found"));
            return;
        }
    }

    auto configDirectory = QSharedPointer<QTemporaryDir>::create();
    if (!configDirectory->isValid()) {
        emit operationCompleted(false, QStringLiteral("Failed to create temporary directory for config"));
        return;
    }

    const QString configPath = configDirectory->filePath(QStringLiteral("config.json"));
    QSaveFile configFile(configPath);
    if (!configFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Failed to write Core configuration: %1").arg(configFile.errorString()));
        return;
    }
    if (configFile.write(config.toUtf8()) != config.toUtf8().size() || !configFile.commit()) {
        emit operationCompleted(false, QStringLiteral("Failed to save Core configuration: %1").arg(configFile.errorString()));
        return;
    }

    // Validate with the exact selected executable before opening a listener. This catches
    // version-specific schema/protocol mismatches instead of treating JSON syntax as support.
    QProcess validator;
    validator.setProcessChannelMode(QProcess::MergedChannels);
    validator.setWorkingDirectory(configDirectory->path());
    validator.setProcessEnvironment(CoreProcess::buildProcessEnvironment(executablePath));
    validator.start(executablePath, coreValidationArguments(instance.coreType, configPath));
    if (!validator.waitForStarted(5000)) {
        emit operationCompleted(false, QStringLiteral("Core configuration validator could not start: %1")
            .arg(validator.errorString()));
        return;
    }
    if (!validator.waitForFinished(15000)) {
        validator.kill();
        validator.waitForFinished(2000);
        emit operationCompleted(false, QStringLiteral("Core configuration validation timed out after 15 seconds."));
        return;
    }
    const QString validationOutput = QString::fromUtf8(validator.readAll()).trimmed();
    if (validator.exitStatus() != QProcess::NormalExit || validator.exitCode() != 0) {
        emit operationCompleted(false, QStringLiteral("%1 rejected this configuration: %2")
            .arg(instance.coreType == CoreType::Xray ? QStringLiteral("Xray") : QStringLiteral("sing-box"),
                 validationOutput.isEmpty()
                    ? QStringLiteral("validator exited with code %1").arg(validator.exitCode())
                    : validationOutput));
        return;
    }

    if (instance.coreType == CoreType::Xray) {
        static XrayAdapter adapter;
        arguments = adapter.argumentsForConfig(configPath);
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

void ApplicationController::stopDependentInstances(const QUuid& upstreamInstanceId) {
    const QList<Instance> allInstances = allManagedInstances();
    QHash<QUuid, QList<QUuid>> dependentMap;
    QHash<QUuid, QString> dependencyErrors;
    for (const Instance& candidate : allInstances) {
        if (candidate.profileId.isNull() || candidate.serverId.isNull()) continue;
        const auto collected = collectServerInstanceDependencies(
            profileRepository_->servers(candidate.profileId), candidate);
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
        appendCoreLog(upstreamInstanceId, QStringLiteral("Dependency shutdown graph warning: ") + stopOrder.error,
            upstream && upstream->coreType == CoreType::Tor);
        return;
    }
    // The inverted graph returns deepest dependents first, so no running child
    // is left pointing at a SOCKS listener that has already been closed.
    for (const QUuid& dependentId : stopOrder.startOrder) {
        coreProcessManager_->stop(dependentId);
        singBoxApiSecrets_.remove(dependentId);
        if (torControlClients_.contains(dependentId))
            torControlClients_.value(dependentId)->cancel();
    }
}

void ApplicationController::stopInstanceCore(const QUuid& instanceId) {
    pendingDependencyStarts_.remove(instanceId);
    torSmartConnectCandidates_.remove(instanceId);
    torSmartConnectIndex_.remove(instanceId);
    torSmartConnectGeneration_.remove(instanceId);
    torSmartConnectRestartPending_.remove(instanceId);
    stopDependentInstances(instanceId);
    coreProcessManager_->stop(instanceId);
    singBoxApiSecrets_.remove(instanceId);
    if (torControlClients_.contains(instanceId))
        torControlClients_.value(instanceId)->cancel();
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
    while (!latencyQueue_.isEmpty() && latencyActiveProbes_.size() < kParallel) {
        const auto [profileId, serverId] = latencyQueue_.dequeue();
        const QUuid uuid(serverId);
        if (!latencyTargets_.contains(uuid)) {
            const auto servers = profileRepository_->servers(QUuid(profileId));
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
    for (const Server& s : profileRepository_->servers(QUuid(profileId))) {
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
    if (!QJsonDocument::fromJson(rulesJson.toUtf8()).isArray() || !QJsonDocument::fromJson(dnsJson.toUtf8()).isObject()) {
        emit operationCompleted(false, QStringLiteral("Routing must be a JSON array and DNS a JSON object"));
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

    stopDependentInstances(id);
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
    return profileRepository_->servers(QUuid(profileId)).size();
}

void ApplicationController::setFavoriteFromUi(const QString& profileId, const QString& serverId, bool favorite) {
    Q_UNUSED(profileId);
    if (!profileRepository_->setFavorite(QUuid(serverId), favorite))
        emit operationCompleted(false, profileRepository_->lastError());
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
    for (const auto& s : profileRepository_->servers(QUuid(profileId))) {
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
    return DatabaseBackupService::createSnapshot(db_->database(), filePath, error);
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

    QFile::remove(rollbackPath);
    focusedInstanceId_.clear();
    refreshModels();
    if (error) error->clear();
    return true;
}

QString ApplicationController::getManagedCorePath(int coreType) const {
    const QString customKey = coreType == 0 ? QStringLiteral("cores/xrayPath")
        : coreType == 1 ? QStringLiteral("cores/singBoxPath") : QStringLiteral("cores/torPath");
    const QString customPath = settings_->value(customKey).toString().trimmed();
    if (!customPath.isEmpty() && QFileInfo::exists(customPath)) return customPath;
    if (coreType == 2) {
        QString torPath = QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores/tor/tor"));
#ifdef Q_OS_WIN
        torPath += QStringLiteral(".exe");
#endif
        return torPath;
    }
    const QDir appDirectory(QCoreApplication::applicationDirPath());
    const QString buildCores = appDirectory.absoluteFilePath(QStringLiteral("../cores"));
    const QString presetBuildCores = appDirectory.absoluteFilePath(QStringLiteral("../../cores"));
    const QString portableCores = appDirectory.absoluteFilePath(QStringLiteral("cores"));
    QString path;
    if (QFileInfo(buildCores).isDir()) path = buildCores;
    else if (QFileInfo(presetBuildCores).isDir()) path = presetBuildCores;
    else if (QFileInfo(portableCores).isDir()) path = portableCores;
    else path = StoragePaths::dataDirectory() + QStringLiteral("/cores");
    if (coreType == 0) path += "/xray";
    else if (coreType == 1) path += "/sing-box";
    else path += "/tor/tor";
#ifdef Q_OS_WIN
    path += ".exe";
#endif
    return path;
}

bool ApplicationController::isCoreInstalled(int coreType) const {
    const QFileInfo binary(getManagedCorePath(coreType));
    if (!binary.exists() || !binary.isFile()) return false;
#ifdef Q_OS_WIN
    return binary.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive) == 0;
#else
    return binary.isExecutable();
#endif
}

// ========================================================================
// New property getters
// ========================================================================

bool ApplicationController::focusedInstanceRunning() const {
    if (focusedInstanceId_.isEmpty()) return false;
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    if (!instanceOpt.has_value()) return false;
    const Instance* runtime = instanceRegistry_->find(instanceOpt->id);
    return runtime && runtime->state == InstanceState::Running;
}

QString ApplicationController::focusedInstanceId() const {
    return focusedInstanceId_;
}

QString ApplicationController::focusedInstanceName() const {
    if (focusedInstanceId_.isEmpty()) return {};
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    return instanceOpt.has_value() ? instanceOpt->name : QString();
}

QString ApplicationController::focusedInstanceCore() const {
    if (focusedInstanceId_.isEmpty()) return {};
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    if (!instanceOpt.has_value()) return {};
    return instanceOpt->coreType == CoreType::Xray ? QStringLiteral("xray") : QStringLiteral("singbox");
}

int ApplicationController::focusedInstanceSocksPort() const {
    if (focusedInstanceId_.isEmpty()) return 0;
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    return instanceOpt.has_value() ? instanceOpt->socksPort : 0;
}

int ApplicationController::focusedInstanceHttpPort() const {
    if (focusedInstanceId_.isEmpty()) return 0;
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    return instanceOpt.has_value() ? instanceOpt->httpPort : 0;
}

QString ApplicationController::focusedInstanceState() const {
    if (focusedInstanceId_.isEmpty()) return QStringLiteral("Stopped");
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    if (!instanceOpt.has_value()) return QStringLiteral("Stopped");
    const Instance* runtime = instanceRegistry_->find(instanceOpt->id);
    if (!runtime) return QStringLiteral("Stopped");
    switch (runtime->state) {
        case InstanceState::Running: return QStringLiteral("Running");
        case InstanceState::Starting: return QStringLiteral("Starting");
        case InstanceState::Stopping: return QStringLiteral("Stopping");
        case InstanceState::Failed: return QStringLiteral("Failed");
        default: return QStringLiteral("Stopped");
    }
}

int ApplicationController::stoppedInstancesCount() const {
    auto instances = instanceRepository_->all();
    int count = 0;
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (!regInstance || regInstance->state == InstanceState::Stopped) {
            count++;
        }
    }
    return count;
}

int ApplicationController::runningInstancesCount() const {
    auto instances = instanceRepository_->all();
    int count = 0;
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (regInstance && regInstance->state == InstanceState::Running) {
            count++;
        }
    }
    return count;
}

bool ApplicationController::xrayReady() const {
    return isCoreInstalled(0);
}

bool ApplicationController::singboxReady() const {
    return isCoreInstalled(1);
}

QString ApplicationController::currentTheme() const {
    return settings_->value("appearance/theme", "graphite").toString();
}

QString ApplicationController::currentAccent() const {
    return settings_->value("appearance/accent", "blue").toString();
}

bool ApplicationController::systemPrefersLight() const {
    return settings_->value("appearance/followSystem", false).toBool() && 
           false;
}

QString ApplicationController::selectedProfileName() const {
    if (activeProfileId_.isEmpty()) return QString();
    QUuid profileUuid(activeProfileId_);
    auto profiles = profileRepository_->profiles();
    for (const auto& profile : profiles) {
        if (profile.id == profileUuid) {
            return profile.name;
        }
    }
    return QString();
}

QVariantList ApplicationController::selectedProfileServers() const {
    if (activeProfileId_.isEmpty()) return {};
    QUuid profileUuid(activeProfileId_);
    auto servers = profileRepository_->servers(profileUuid);
    QVariantList result;
    for (const auto& server : servers) {
        result.append(prepareServerMap(server));
    }
    return result;
}

QString ApplicationController::configEditorJson() const {
    return configEditorText_;
}

bool ApplicationController::configEditorValid() const {
    return configEditorValid_;
}

QString ApplicationController::configEditorStatus() const {
    return configEditorStatus_;
}

bool ApplicationController::configEditorCoreValid() const {
    return configEditorCoreValid_;
}

QString ApplicationController::configEditorCoreStatus() const {
    return configEditorCoreStatus_;
}

bool ApplicationController::configEditorPortsFree() const {
    return configEditorPortsFree_;
}

QString ApplicationController::configEditorPortsStatus() const {
    return configEditorPortsStatus_;
}

bool ApplicationController::configEditorChainValid() const {
    return configEditorChainValid_;
}

QString ApplicationController::configEditorChainStatus() const {
    return configEditorChainStatus_;
}

QVariantMap ApplicationController::configEditorOutline() const {
    return configEditorOutline_;
}

QVariantMap ApplicationController::appSettings() const {
    QVariantMap map;
    map["uiScale"] = settings_->value("appearance/uiScale", 100).toInt();
    map["density"] = settings_->value("appearance/density", "comfortable").toString();
    map["cornerRadius"] = settings_->value("appearance/cornerRadius", 12).toInt();
    map["codeFont"] = settings_->value("appearance/codeFont", "JetBrains Mono").toString();
    map["followSystem"] = settings_->value("appearance/followSystem", false).toBool();
    map["accentColor"] = settings_->value("appearance/accentColor", settings_->value("appearance/accent", "blue")).toString();
    map["themePreset"] = settings_->value("appearance/themePreset", "graphite").toString();
    map["customTokensJson"] = settings_->value("appearance/customTokensJson", "{}").toString();
    map["uiFont"] = settings_->value("appearance/uiFont", "Inter").toString();
    return map;
}

// ========================================================================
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

QString ApplicationController::createProfileFromUi(const QString& name) {
    Profile profile;
    profile.id = QUuid::createUuid();
    const QString requestedName = name.trimmed().isEmpty() ? QStringLiteral("Profile") : name.trimmed();
    profile.name = generateUniqueProfileName(requestedName);
    if (!profileRepository_->saveProfile(profile)) {
        emit operationCompleted(false, QStringLiteral("Failed to create Profile: %1").arg(profileRepository_->lastError()));
        return {};
    }
    if (activeProfileId_.isEmpty())
        setActiveProfileId(profile.id.toString(QUuid::WithoutBraces));
    emit operationCompleted(true, QStringLiteral("Profile created"));
    emitUiDataChanged();
    return profile.id.toString(QUuid::WithoutBraces);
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

QVariantMap ApplicationController::serverDeletionImpactFromUi(const QString& profileId, const QString& serverId) const {
    QVariantMap result;
    result.insert(QStringLiteral("allowed"), false);
    const QUuid profileUuid(profileId);
    const QUuid serverUuid(serverId);
    if (profileUuid.isNull() || serverUuid.isNull()) {
        result.insert(QStringLiteral("message"), QStringLiteral("Invalid Profile or Server identifier."));
        return result;
    }

    const auto servers = profileRepository_->servers(profileUuid);
    const auto target = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& server) { return server.id == serverUuid; });
    if (target == servers.cend()) {
        result.insert(QStringLiteral("message"), QStringLiteral("The Server does not belong to the selected Profile."));
        return result;
    }
    result.insert(QStringLiteral("serverName"), target->name);

    QStringList instanceUsers;
    for (const Instance& instance : instanceRepository_->all()) {
        if (instance.profileId != profileUuid)
            continue;
        if (instance.serverId == serverUuid || instance.chainServerIds.contains(serverUuid))
            instanceUsers.append(instance.name);
    }

    QStringList chainUsers;
    for (const Server& candidate : servers) {
        if (candidate.id == serverUuid)
            continue;
        const QJsonDocument document = QJsonDocument::fromJson(candidate.settingsJson.toUtf8());
        if (!document.isObject())
            continue;
        const QJsonObject settings = document.object();
        bool referencesTarget = false;
        for (const QString& key : {QStringLiteral("serverIds"), QStringLiteral("dialerServerIds")}) {
            const QJsonArray dependencies = settings.value(key).toArray();
            for (const QJsonValue& dependency : dependencies) {
                if (QUuid(dependency.toString()) == serverUuid) {
                    referencesTarget = true;
                    break;
                }
            }
            if (referencesTarget)
                break;
        }
        if (referencesTarget)
            chainUsers.append(candidate.name);
    }

    result.insert(QStringLiteral("instances"), instanceUsers);
    result.insert(QStringLiteral("dependentServers"), chainUsers);
    const bool allowed = instanceUsers.isEmpty() && chainUsers.isEmpty();
    result.insert(QStringLiteral("allowed"), allowed);
    if (!allowed) {
        QString message = QStringLiteral("This Server cannot be deleted yet.");
        if (!instanceUsers.isEmpty())
            message += QStringLiteral("\nSelected by Instances: %1. Choose another Server first.")
                .arg(instanceUsers.join(QStringLiteral(", ")));
        if (!chainUsers.isEmpty())
            message += QStringLiteral("\nReferenced by dependent Servers/Chains: %1. Edit or delete those first.")
                .arg(chainUsers.join(QStringLiteral(", ")));
        result.insert(QStringLiteral("message"), message);
    } else {
        result.insert(QStringLiteral("message"), QString());
    }
    return result;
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

void ApplicationController::setCustomCorePathFromUi(int coreType, const QUrl& fileUrl) {
    if (coreType < 0 || coreType > 2) { emit operationCompleted(false, QStringLiteral("Unsupported core type")); return; }
    if (coreType == 2) {
        emit operationCompleted(false, QStringLiteral("Tor must be imported as a complete Expert Bundle from Core Manager; selecting only its executable is disabled."));
        return;
    }
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    const QFileInfo binary(path);
    if (!binary.exists() || !binary.isFile()) { emit operationCompleted(false, QStringLiteral("Selected core binary does not exist")); return; }
#ifndef Q_OS_WIN
    if (!binary.isExecutable()) { emit operationCompleted(false, QStringLiteral("Selected file is not executable")); return; }
#endif
    const QString canonicalPath = binary.canonicalFilePath();
    if (canonicalPath.isEmpty()) { emit operationCompleted(false, QStringLiteral("Cannot resolve the selected core file path")); return; }
    const QString otherCoreKey = coreType == 0 ? QStringLiteral("cores/singBoxPath") : QStringLiteral("cores/xrayPath");
    const QString otherPath = QFileInfo(settings_->value(otherCoreKey).toString()).canonicalFilePath();
    if (!otherPath.isEmpty() && otherPath == canonicalPath) {
        emit operationCompleted(false, QStringLiteral("Xray and sing-box cannot use the same executable file"));
        return;
    }
    const QString key = coreType == 0 ? QStringLiteral("cores/xrayPath") : QStringLiteral("cores/singBoxPath");
    settings_->setValue(key, canonicalPath);
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Core binary path saved"));
    emitUiDataChanged();
}

void ApplicationController::clearCustomCorePathFromUi(int coreType) {
    if (coreType < 0 || coreType > 1) {
        emit operationCompleted(false, QStringLiteral("Only Xray and sing-box support a custom executable path."));
        return;
    }
    const QString key = coreType == 0 ? QStringLiteral("cores/xrayPath") : QStringLiteral("cores/singBoxPath");
    settings_->remove(key);
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Custom core path cleared; CoreDeck will use its managed path."));
    emitUiDataChanged();
}

// ========================================================================
// Logs
// ========================================================================

QString ApplicationController::getInstanceLogsFromUi(const QString& instanceId, int maxLines) const {
    return getInstanceLogs(QUuid(instanceId), maxLines);
}

QString ApplicationController::getAccessLogsFromUi(const QString& instanceId, int maxLines) const {
    return getAccessLogs(QUuid(instanceId), maxLines);
}

QString ApplicationController::getAppLogsFromUi(int maxLines) const {
    return getAppLogs(maxLines);
}

void ApplicationController::clearLogsFromUi(const QString& instanceId, const QString& tab) {
    QString path;
    if (tab == QStringLiteral("Access log")) {
        if (instanceId.isEmpty()) { emit operationCompleted(false, QStringLiteral("Select an instance before clearing its access log")); return; }
        const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
        const QString base = service && service->id == QUuid(instanceId) ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(QUuid(instanceId));
        path = base + QStringLiteral("/logs/access.log");
    } else if (tab == QStringLiteral("CoreDeck events") || instanceId.isEmpty()) {
        path = StoragePaths::dataDirectory() + QStringLiteral("/logs/app.log");
    } else {
        const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
        const QString base = service && service->id == QUuid(instanceId) ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(QUuid(instanceId));
        path = base + QStringLiteral("/logs/core.log");
    }
    QFile file(path);
    if (!file.exists()) { emit operationCompleted(true, QStringLiteral("There are no log entries to clear")); return; }
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) { emit operationCompleted(false, QStringLiteral("Unable to clear log file: %1").arg(file.errorString())); return; }
    file.close();
    emit operationCompleted(true, QStringLiteral("Log cleared"));
    emitUiDataChanged();
}

void ApplicationController::exportLogsFromUi(const QString& instanceId, const QString& tab, const QUrl& fileUrl) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    if (path.isEmpty()) { emit operationCompleted(false, QStringLiteral("Choose a local file to export logs")); return; }
    QString contents;
    if (tab == QStringLiteral("Access log")) {
        if (instanceId.isEmpty()) { emit operationCompleted(false, QStringLiteral("Select an instance before exporting its access log")); return; }
        contents = getAccessLogsFromUi(instanceId, 50000);
    } else if (tab == QStringLiteral("CoreDeck events") || instanceId.isEmpty()) {
        contents = getAppLogsFromUi(50000);
    } else {
        contents = getInstanceLogsFromUi(instanceId, 50000);
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { emit operationCompleted(false, QStringLiteral("Unable to export logs: %1").arg(file.errorString())); return; }
    const QByteArray data = contents.toUtf8();
    if (file.write(data) != data.size() || !file.commit()) { emit operationCompleted(false, QStringLiteral("Unable to finish log export: %1").arg(file.errorString())); return; }
    emit operationCompleted(true, QStringLiteral("Logs exported"));
}

// ========================================================================
// Settings
// ========================================================================

QVariantMap ApplicationController::getSettingsFromUi() const {
    return getSettings();
}

void ApplicationController::setSettingFromUi(const QString& key, const QVariant& value) {
    setSetting(key, value);
}

void ApplicationController::setAppearancePreferenceFromUi(const QString& key, const QVariant& value) {
    settings_->setValue("appearance/" + key, value);
    settings_->sync();
    emitUiDataChanged();
}

void ApplicationController::applyThemeFromUi() {
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Appearance preferences saved"));
    emitUiDataChanged();
}

void ApplicationController::exportThemeTokensFromUi(const QUrl& fileUrl, const QString& json) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    if (path.isEmpty() || parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit operationCompleted(false, QStringLiteral("Choose a local file and provide a valid theme-token JSON object"));
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Unable to export theme tokens: %1").arg(file.errorString()));
        return;
    }
    const QByteArray data = document.toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size() || !file.commit()) {
        emit operationCompleted(false, QStringLiteral("Unable to finish theme-token export: %1").arg(file.errorString()));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Theme tokens exported"));
}

void ApplicationController::importThemeFromUi(const QUrl& fileUrl) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    if (path.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Choose a local theme JSON file"));
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Unable to read theme file: %1").arg(file.errorString()));
        return;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit operationCompleted(false, QStringLiteral("Theme file is not a valid JSON object"));
        return;
    }
    const QSet<QString> allowed = {
        QStringLiteral("background"), QStringLiteral("panel"), QStringLiteral("surface"),
        QStringLiteral("secondarySurface"), QStringLiteral("sunken"), QStringLiteral("code"),
        QStringLiteral("border"), QStringLiteral("borderStrong"), QStringLiteral("rowDivider"),
        QStringLiteral("text"), QStringLiteral("secondaryText"), QStringLiteral("muted"),
        QStringLiteral("success"), QStringLiteral("successSoft"), QStringLiteral("warning"),
        QStringLiteral("warningSoft"), QStringLiteral("danger"), QStringLiteral("dangerSoft"),
        QStringLiteral("backdrop")
    };
    QJsonObject sanitized;
    const QJsonObject input = document.object();
    for (auto it = input.begin(); it != input.end(); ++it) {
        if (!allowed.contains(it.key()) || !it.value().isString()) continue;
        const QColor color(it.value().toString());
        if (!color.isValid()) {
            emit operationCompleted(false, QStringLiteral("Invalid color value for token: %1").arg(it.key()));
            return;
        }
        sanitized.insert(it.key(), color.name(QColor::HexArgb));
    }
    if (sanitized.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("No supported color tokens were found"));
        return;
    }
    settings_->setValue("appearance/customTokensJson",
        QString::fromUtf8(QJsonDocument(sanitized).toJson(QJsonDocument::Compact)));
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Custom theme tokens imported"));
    emitUiDataChanged();
}

// ========================================================================
// Traffic/Statistics
// ========================================================================

QVariantList ApplicationController::getTrafficDataFromUi() const {
    return getTrafficData();
}

void ApplicationController::refreshTrafficDataFromUi() {
    refreshTrafficData();
}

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