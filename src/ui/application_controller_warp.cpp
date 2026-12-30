#include "ui/application_controller.h"

#include "core/singbox_adapter.h"
#include "core/singbox_runtime_info.h"
#include "core/singbox_config_builder.h"
#include "core/core_validation_runner.h"
#include "application/port_allocator.h"
#include "application/instance_warp_policy.h"

#include <algorithm>
#include <limits>
#include <optional>

#include <QCoreApplication>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QSharedPointer>
#include <QTemporaryDir>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonParseError>
#include <QTimer>
#include <QHostAddress>
#include <QRegularExpression>
#include <QUrl>

#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFileInfo>
#include <QCoreApplication>

namespace coredeck {
namespace {

bool resolveWarpProxyPort(const QString& instanceId, InstanceRegistry* registry,
                          quint16* port, QString* error)
{
    if (port) *port = 0;
    if (instanceId.trimmed().isEmpty()) return true;
    const QUuid id = QUuid::fromString(instanceId);
    if (id.isNull()) {
        if (error) *error = QStringLiteral("Select a valid running Instance or Tor service as the WARP API proxy.");
        return false;
    }
    const Instance* instance = registry ? registry->find(id) : nullptr;
    if (!instance || instance->state != InstanceState::Running || instance->socksPort <= 0) {
        if (error) *error = QStringLiteral("The selected WARP API proxy must be fully Running and expose a SOCKS port.");
        return false;
    }
    if (port) *port = static_cast<quint16>(instance->socksPort);
    return true;
}

} // namespace

QVariantMap ApplicationController::warpStatusFromUi() const
{
    QVariantMap status = warpManager_ ? warpManager_->status() : QVariantMap{};
    status.insert(QStringLiteral("busy"), warpManager_ && warpManager_->isBusy());
    status.insert(QStringLiteral("error"), warpManager_ ? warpManager_->lastError() : QStringLiteral("WARP manager is unavailable."));
    status.insert(QStringLiteral("termsUrl"), QStringLiteral("https://www.cloudflare.com/application/terms/"));
    const QVariantMap coreStatus = getCoreStatusFromUi();
    const bool runtimeSelected = coreStatus.value(QStringLiteral("useSingBoxLx")).toBool();
    const bool runtimeVerified = coreStatus.value(QStringLiteral("singBoxLxVerified")).toBool();
    status.insert(QStringLiteral("runtimeSelected"), runtimeSelected);
    status.insert(QStringLiteral("runtimeVerified"), runtimeVerified);
    status.insert(QStringLiteral("runtimeVersion"), coreStatus.value(QStringLiteral("singBoxLxVerifiedVersion")));
    const Instance service = warpRuntimeAdapter();
    const Instance* runtimeInstance = !service.id.isNull() && instanceRegistry_ ? instanceRegistry_->find(service.id) : nullptr;
    status.insert(QStringLiteral("serviceEnabled"), !service.id.isNull());
    status.insert(QStringLiteral("serviceId"), service.id.toString(QUuid::WithoutBraces));
    status.insert(QStringLiteral("serviceRunning"), runtimeInstance && runtimeInstance->state == InstanceState::Running);
    status.insert(QStringLiteral("serviceStarting"), runtimeInstance && runtimeInstance->state == InstanceState::Starting);
    status.insert(QStringLiteral("serviceState"), runtimeInstance ? instanceStateName(runtimeInstance->state) : QStringLiteral("Stopped"));
    status.insert(QStringLiteral("serviceSocksPort"), service.socksPort);
    status.insert(QStringLiteral("serviceHttpPort"), service.httpPort);
    status.insert(QStringLiteral("serviceAutoStart"), service.autoStart);
    const QSettings warpPrefs;
    status.insert(QStringLiteral("endpointMode"), warpPrefs.value(QStringLiteral("warp/endpointMode"), QStringLiteral("auto")).toString());
    status.insert(QStringLiteral("manualEndpoint"), warpPrefs.value(QStringLiteral("warp/manualEndpoint")).toString());
    status.insert(QStringLiteral("manualEndpointPort"), warpPrefs.value(QStringLiteral("warp/manualEndpointPort"), 443).toInt());
    status.insert(QStringLiteral("autoEndpoint"), warpPrefs.value(QStringLiteral("warp/autoEndpoint")).toString());
    status.insert(QStringLiteral("autoEndpointPort"), warpPrefs.value(QStringLiteral("warp/autoEndpointPort"), 443).toInt());
    const QJsonArray autoEndpoints = QJsonDocument::fromJson(
        warpPrefs.value(QStringLiteral("warp/autoEndpoints")).toString().toUtf8()).array();
    status.insert(QStringLiteral("autoEndpointCount"), autoEndpoints.size());
    status.insert(QStringLiteral("autoEndpoints"), autoEndpoints.toVariantList());
    status.insert(QStringLiteral("vhttp"), warpPrefs.value(QStringLiteral("warp/vhttp"), QStringLiteral("auto")).toString());
    status.insert(QStringLiteral("sni"), warpPrefs.value(QStringLiteral("warp/sni"), QStringLiteral("www.cloudflare.com")).toString());
    status.insert(QStringLiteral("uri"), warpPrefs.value(QStringLiteral("warp/uri"), QStringLiteral("https://cloudflareaccess.com")).toString());
    status.insert(QStringLiteral("mtu"), warpPrefs.value(QStringLiteral("warp/mtu"), 1280).toInt());
    status.insert(QStringLiteral("endpointScanBusy"), warpEndpointScanner_ && warpEndpointScanner_->isBusy());
    status.insert(QStringLiteral("endpointScanResults"), warpEndpointScanner_ ? warpEndpointScanner_->results() : QVariantList{});
    status.insert(QStringLiteral("exitIp"), warpExitIp_);
    status.insert(QStringLiteral("exitCountry"), warpExitCountry_);
    status.insert(QStringLiteral("exitCheckBusy"), warpExitCheckBusy_);
    status.insert(QStringLiteral("exitError"), warpExitError_);
    status.insert(QStringLiteral("activeEndpoint"), warpActiveEndpoint_);
    status.insert(QStringLiteral("endpointHealth"), warpEndpointHealth_);
    const auto traffic = trafficCounters_.value(service.id, qMakePair<quint64, quint64>(0, 0));
    status.insert(QStringLiteral("uploadTotal"), QVariant::fromValue<qulonglong>(traffic.first));
    status.insert(QStringLiteral("downloadTotal"), QVariant::fromValue<qulonglong>(traffic.second));
    if (runtimeSelected && !runtimeVerified && status.value(QStringLiteral("error")).toString().isEmpty())
        status.insert(QStringLiteral("error"), QStringLiteral("The selected sing-box-lx binary changed or has not been verified. Reinstall or reselect it in Core Manager."));
    return status;
}


void ApplicationController::scanWarpEndpointsFromUi(const QString& candidateText)
{
    if (!warpManager_ || !warpManager_->isRegistered() || !warpEndpointScanner_) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before scanning MASQUE endpoints."));
        return;
    }
    if (warpEndpointScanner_->isBusy()) {
        emit operationCompleted(false, QStringLiteral("A WARP endpoint scan is already in progress."));
        return;
    }
    QStringList candidates;
    const QVariantMap account = warpManager_->status();
    const QString endpointV4 = account.value(QStringLiteral("endpointV4")).toString().trimmed();
    const QString endpointV6 = account.value(QStringLiteral("endpointV6")).toString().trimmed();
    if (!endpointV4.isEmpty()) candidates.append(endpointV4 + QStringLiteral(":443"));
    if (!endpointV6.isEmpty()) candidates.append(QLatin1Char('[') + endpointV6 + QStringLiteral("]:443"));
    const QSettings prefs;
    if (prefs.value(QStringLiteral("warp/endpointMode"), QStringLiteral("auto")).toString() == QStringLiteral("manual")) {
        const QString manual = prefs.value(QStringLiteral("warp/manualEndpoint")).toString().trimmed();
        const int manualPort = prefs.value(QStringLiteral("warp/manualEndpointPort"), 443).toInt();
        if (!manual.isEmpty()) candidates.append(manual.contains(QLatin1Char(':'))
            ? QLatin1Char('[') + manual + QStringLiteral("]:%1").arg(manualPort)
            : manual + QStringLiteral(":%1").arg(manualPort));
    }
    candidates.append(candidateText.split(QRegularExpression(QStringLiteral("[\\r\\n,;]+")), Qt::SkipEmptyParts));
    if (candidates.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Cloudflare did not provide an endpoint. Enter one or more IP addresses to scan."));
        return;
    }
    warpEndpointScanner_->scan(candidates, 443, 1800);
    emitUiDataChanged();
}


bool ApplicationController::autoSelectFastestWarpEndpointFromUi()
{
    if (!warpManager_ || !warpManager_->isRegistered() || !warpEndpointScanner_ || warpEndpointScanner_->isBusy()) {
        emit operationCompleted(false, QStringLiteral("Register WARP and finish the endpoint scan first."));
        return false;
    }
    const Instance service = warpRuntimeAdapter();
    const Instance* runtime = !service.id.isNull() && instanceRegistry_ ? instanceRegistry_->find(service.id) : nullptr;
    if (runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed) {
        emit operationCompleted(false, QStringLiteral("Stop the WARP service before changing its automatic endpoint."));
        return false;
    }

    QVariantList candidates;
    for (const QVariant& value : warpEndpointScanner_->results()) {
        const QVariantMap candidate = value.toMap();
        if (!candidate.value(QStringLiteral("reachable")).toBool()
            || !candidate.value(QStringLiteral("usable")).toBool())
            continue;
        const qint64 latency = candidate.value(QStringLiteral("latencyMs")).toLongLong();
        if (latency < 0) continue;
        candidates.append(QVariantMap{
            {QStringLiteral("host"), candidate.value(QStringLiteral("host")).toString()},
            {QStringLiteral("port"), candidate.value(QStringLiteral("port")).toInt()},
            {QStringLiteral("latencyMs"), latency}
        });
    }
    std::sort(candidates.begin(), candidates.end(), [](const QVariant& left, const QVariant& right) {
        return left.toMap().value(QStringLiteral("latencyMs")).toLongLong()
            < right.toMap().value(QStringLiteral("latencyMs")).toLongLong();
    });
    if (candidates.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("No usable endpoint completed a TCP connection. Scan endpoints first."));
        return false;
    }
    if (candidates.size() > 16) candidates = candidates.mid(0, 16);

    const QVariantMap best = candidates.first().toMap();
    QJsonArray persistedCandidates;
    for (const QVariant& candidate : candidates)
        persistedCandidates.append(QJsonObject::fromVariantMap(candidate.toMap()));

    QSettings prefs;
    prefs.setValue(QStringLiteral("warp/endpointMode"), QStringLiteral("auto"));
    prefs.setValue(QStringLiteral("warp/autoEndpoint"), best.value(QStringLiteral("host")).toString());
    prefs.setValue(QStringLiteral("warp/autoEndpointPort"), best.value(QStringLiteral("port")).toInt());
    prefs.setValue(QStringLiteral("warp/autoEndpoints"),
        QString::fromUtf8(QJsonDocument(persistedCandidates).toJson(QJsonDocument::Compact)));
    prefs.sync();
    if (prefs.status() != QSettings::NoError) {
        emit operationCompleted(false, QStringLiteral("Unable to persist the automatic WARP endpoint candidates."));
        return false;
    }
    emit operationCompleted(true, QStringLiteral("Saved %1 TCP-reachable WARP endpoints. sing-box-lx will health-check the MASQUE tunnels and switch away from failed endpoints automatically; the TCP latency order is only the initial preference.")
        .arg(candidates.size()));
    emitUiDataChanged();
    return true;
}

void ApplicationController::cancelWarpEndpointScanFromUi()
{
    if (warpEndpointScanner_) warpEndpointScanner_->cancel();
}

bool ApplicationController::applyWarpScannedEndpointFromUi(const QString& host, int port)
{
    const QSettings prefs;
    return saveWarpEndpointSettingsFromUi(
        QStringLiteral("manual"), host, port,
        prefs.value(QStringLiteral("warp/vhttp"), QStringLiteral("auto")).toString(),
        prefs.value(QStringLiteral("warp/sni"), QStringLiteral("www.cloudflare.com")).toString(),
        prefs.value(QStringLiteral("warp/uri"), QStringLiteral("https://cloudflareaccess.com")).toString(),
        prefs.value(QStringLiteral("warp/mtu"), 1280).toInt());
}

void ApplicationController::registerWarpDeviceFromUi(const QString& proxyInstanceId, bool termsAccepted)
{
    if (!warpManager_) {
        emit operationCompleted(false, QStringLiteral("WARP manager is unavailable."));
        return;
    }
    if (!termsAccepted) {
        emit operationCompleted(false, QStringLiteral("You must review and accept Cloudflare's application terms before registering a WARP device."));
        return;
    }
    quint16 proxyPort = 0;
    QString error;
    if (!resolveWarpProxyPort(proxyInstanceId, instanceRegistry_.get(), &proxyPort, &error)) {
        emit operationCompleted(false, error);
        return;
    }
    warpManager_->registerDevice(termsAccepted, proxyPort);
}

void ApplicationController::refreshWarpDeviceFromUi(const QString& proxyInstanceId)
{
    if (!warpManager_) { emit operationCompleted(false, QStringLiteral("WARP manager is unavailable.")); return; }
    quint16 proxyPort = 0;
    QString error;
    if (!resolveWarpProxyPort(proxyInstanceId, instanceRegistry_.get(), &proxyPort, &error)) {
        emit operationCompleted(false, error);
        return;
    }
    warpManager_->refreshAccount(proxyPort);
}

void ApplicationController::setWarpLicenseFromUi(const QString& license, const QString& proxyInstanceId)
{
    if (!warpManager_) { emit operationCompleted(false, QStringLiteral("WARP manager is unavailable.")); return; }
    quint16 proxyPort = 0;
    QString error;
    if (!resolveWarpProxyPort(proxyInstanceId, instanceRegistry_.get(), &proxyPort, &error)) {
        emit operationCompleted(false, error);
        return;
    }
    warpManager_->setLicense(license, proxyPort);
}

void ApplicationController::removeWarpDeviceFromUi(const QString& proxyInstanceId)
{
    if (!warpManager_) { emit operationCompleted(false, QStringLiteral("WARP manager is unavailable.")); return; }
    quint16 proxyPort = 0;
    QString error;
    const Instance service = warpRuntimeAdapter();
    if (!service.id.isNull() && proxyInstanceId.trimmed() == service.id.toString(QUuid::WithoutBraces)) {
        emit operationCompleted(false, QStringLiteral("Use a different proxy to remove the WARP device; the service being removed cannot proxy its own deletion."));
        return;
    }
    if (!resolveWarpProxyPort(proxyInstanceId, instanceRegistry_.get(), &proxyPort, &error)) {
        emit operationCompleted(false, error);
        return;
    }
    const Instance* runtime = !service.id.isNull() && instanceRegistry_ ? instanceRegistry_->find(service.id) : nullptr;
    if (runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed) {
        emit operationCompleted(false, QStringLiteral("Stop the WARP service first. Its dependent Instances are stopped with it."));
        return;
    }
    warpManager_->removeDevice(proxyPort);
}

QString ApplicationController::addWarpServerToActiveProfileFromUi()
{
    if (!warpManager_ || !warpManager_->isRegistered()) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before adding it to a Profile."));
        return {};
    }
    if (!settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool()) {
        emit operationCompleted(false, QStringLiteral("Install and select the verified sing-box-lx runtime before adding a WARP MASQUE server."));
        return {};
    }
    const SingBoxAdapter adapter;
    const QString executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
    const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
    if (!runtime.valid || !runtime.singBoxLx) {
        emit operationCompleted(false, QStringLiteral("The selected sing-box-lx executable is not verified: %1").arg(runtime.error));
        return {};
    }

    QUuid profileId = QUuid::fromString(activeProfileId_);
    if (profileId.isNull()) {
        const QList<Profile> profiles = profileRepository_ ? profileRepository_->profiles() : QList<Profile>{};
        if (!profiles.isEmpty()) profileId = profiles.first().id;
    }
    if (profileId.isNull()) {
        emit operationCompleted(false, QStringLiteral("Create a Profile before adding the managed WARP server."));
        return {};
    }

    const QList<Server> existing = profileRepository_->servers(profileId);
    int nextOrder = 0;
    for (const Server& server : existing) {
        nextOrder = qMax(nextOrder, server.sortOrder + 1);
        const QJsonObject settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        if (server.protocol.compare(QStringLiteral("masque"), Qt::CaseInsensitive) == 0 &&
            settings.value(QStringLiteral("warpManaged")).toBool()) {
            emit operationCompleted(true, QStringLiteral("This Profile already contains the managed Cloudflare WARP server."));
            return server.id.toString(QUuid::WithoutBraces);
        }
    }

    const QVariantMap warp = warpManager_->status();
    const QString accountType = warp.value(QStringLiteral("accountType")).toString().toLower();
    Server server;
    server.profileId = profileId;
    server.name = (accountType == QStringLiteral("limited") || accountType == QStringLiteral("unlimited"))
        ? QStringLiteral("Cloudflare WARP+") : QStringLiteral("Cloudflare WARP");
    server.protocol = QStringLiteral("masque");
    server.address = QStringLiteral("managed-warp");
    server.port = 443;
    server.sortOrder = nextOrder;
    server.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("warpManaged"), true}
    }).toJson(QJsonDocument::Compact));
    if (!profileRepository_->saveServer(server)) {
        emit operationCompleted(false, QStringLiteral("Unable to add WARP to the Profile: %1").arg(profileRepository_->lastError()));
        return {};
    }
    emit operationCompleted(true, QStringLiteral("Managed Cloudflare WARP server added to the selected Profile. Its private key and token remain in encrypted local storage."));
    emitUiDataChanged();
    return server.id.toString(QUuid::WithoutBraces);
}


Instance ApplicationController::warpRuntimeAdapter() const
{
    if (!warpManager_ || !warpManager_->isRegistered()) {
        Instance empty;
        empty.id = QUuid();
        return empty;
    }
    const QString deviceId = warpManager_->status().value(QStringLiteral("deviceId")).toString();
    if (deviceId.isEmpty()) {
        Instance empty;
        empty.id = QUuid();
        return empty;
    }
    Instance instance;
    instance.id = QUuid::createUuidV5(QUuid(), QByteArrayLiteral("CoreDeck.WARP.") + deviceId.toUtf8());
    instance.name = QStringLiteral("WARP Service");
    instance.coreType = CoreType::SingBox;
    const QSettings prefs;
    instance.socksPort = static_cast<quint16>(prefs.value(QStringLiteral("warp/serviceSocksPort"), 17890).toUInt());
    instance.httpPort = static_cast<quint16>(prefs.value(QStringLiteral("warp/serviceHttpPort"), 17891).toUInt());
    instance.autoStart = prefs.value(QStringLiteral("warp/serviceAutoStart"), false).toBool();
    instance.logLevel = LogLevel::Info;
    instance.optionsJson = QStringLiteral("{}");
    return instance;
}

void ApplicationController::startWarpServiceFromUi()
{
    const Instance service = warpRuntimeAdapter();
    if (service.id.isNull()) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before starting the standalone WARP service."));
        return;
    }
    startInstanceCore(service.id);
}

void ApplicationController::stopWarpServiceFromUi()
{
    const Instance service = warpRuntimeAdapter();
    if (service.id.isNull()) return;
    if (!stopInstanceCore(service.id)) {
        emit operationCompleted(false, QStringLiteral("WARP cannot be stopped safely while dependent Instances are active."));
        return;
    }
    emit operationCompleted(true, QStringLiteral("WARP service is stopping."));
    emitUiDataChanged();
}

void ApplicationController::startWarpServiceCore()
{
    const Instance instance = warpRuntimeAdapter();
    if (instance.id.isNull()) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before starting the standalone WARP service."));
        return;
    }
    if (instance.socksPort == 0 || instance.socksPort > 45535 || instance.httpPort == 0
        || instance.httpPort == instance.socksPort
        || static_cast<quint32>(instance.socksPort) + 20000 == instance.httpPort) {
        emit operationCompleted(false, QStringLiteral("WARP SOCKS/HTTP ports are invalid."));
        return;
    }
    const Instance* registered = instanceRegistry_ ? instanceRegistry_->find(instance.id) : nullptr;
    if (registered && (registered->state == InstanceState::Starting || registered->state == InstanceState::Running))
        return;

    QSettings prefs;
    if (!prefs.value(QStringLiteral("cores/useSingBoxLx"), false).toBool()) {
        emit operationCompleted(false, QStringLiteral("WARP requires the verified sing-box-lx runtime. Select it in Core Manager first."));
        return;
    }
    SingBoxAdapter adapter;
    const QString executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
    const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
    if (!runtime.valid || !runtime.singBoxLx) {
        emit operationCompleted(false, QStringLiteral("The selected sing-box-lx runtime is not verified: %1").arg(runtime.error));
        return;
    }

    PortAllocator allocator;
    if (!allocator.reserveSpecific({instance.socksPort, instance.httpPort,
            static_cast<quint16>(instance.socksPort + 20000)}, allManagedInstances(), instance.id)) {
        emit operationCompleted(false, QStringLiteral("One or more WARP local proxy ports are already in use."));
        return;
    }

    Server server;
    server.name = QStringLiteral("Cloudflare WARP (managed service)");
    server.protocol = QStringLiteral("masque");
    server.address = QStringLiteral("managed-warp");
    server.port = 443;
    server.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("warpManaged"), true}
    }).toJson(QJsonDocument::Compact));

    const QString apiSecret = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const SingBoxConfigBuildResult built = SingBoxConfigBuilder().build(instance, server, apiSecret);
    if (!built.ok) {
        emit operationCompleted(false, QStringLiteral("Unable to build standalone WARP configuration: %1").arg(built.error));
        return;
    }

    const auto configDirectory = QSharedPointer<QTemporaryDir>::create();
    if (!configDirectory->isValid()) {
        emit operationCompleted(false, QStringLiteral("Unable to create the private WARP runtime directory."));
        return;
    }
    const QString configPath = configDirectory->filePath(QStringLiteral("config.json"));
    QSaveFile configFile(configPath);
    const QByteArray configBytes = built.document.toJson(QJsonDocument::Compact);
    if (!configFile.open(QIODevice::WriteOnly) || configFile.write(configBytes) != configBytes.size()
        || !configFile.commit() ||
        !QFile::setPermissions(configPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        emit operationCompleted(false, QStringLiteral("Unable to write a private WARP runtime configuration: %1").arg(configFile.errorString()));
        return;
    }

    const CoreValidationResult validation = CoreValidationRunner::validateFile(
        CoreType::SingBox, executable, configPath, configDirectory->path());
    if (!validation.valid) {
        emit operationCompleted(false, QStringLiteral("sing-box-lx rejected the WARP service configuration: %1").arg(validation.error));
        return;
    }

    Instance runtimeInstance = instance;
    runtimeInstance.state = InstanceState::Starting;
    if (instanceRegistry_->find(instance.id)) instanceRegistry_->update(runtimeInstance);
    else if (!instanceRegistry_->add(runtimeInstance)) {
        emit operationCompleted(false, QStringLiteral("Unable to register the standalone WARP runtime."));
        return;
    }

    warpActiveEndpoint_.clear();
    warpEndpointHealth_.clear();
    emitUiDataChanged();
    CoreProcess* process = coreProcessManager_->start(instance.id, executable,
        adapter.argumentsForConfig(configPath), configDirectory->path());
    if (!process) {
        emit operationCompleted(false, QStringLiteral("Unable to start the standalone WARP sing-box-lx process."));
        return;
    }
    instanceConfigDirectories_.insert(instance.id, configDirectory);
    singBoxApiSecrets_.insert(instance.id, apiSecret);
    connect(process, &CoreProcess::stateChanged, this,
        [this, id = instance.id](InstanceState state) {
            onCoreProcessStateChanged(id, state);
            if (state == InstanceState::Running)
                QTimer::singleShot(700, this, [this] {
                    refreshWarpActiveEndpointFromUi();
                    checkWarpExitFromUi();
                });
            else if (state == InstanceState::Stopped || state == InstanceState::Failed)
                refreshWarpActiveEndpointFromUi();
        });
    connect(process, &CoreProcess::logMessage, this,
        [this, id = instance.id](const QString& message) { onCoreProcessLog(id, message); });
    connect(process, &CoreProcess::processError, this,
        [this, id = instance.id](const QString& error) { onCoreProcessError(id, error); });
    connect(process, &CoreProcess::finished, this,
        [this, id = instance.id](int code, QProcess::ExitStatus status) { onCoreProcessFinished(id, code, status); });
    emit operationCompleted(true, QStringLiteral("Standalone WARP service is starting on SOCKS5 %1 and HTTP %2.")
        .arg(instance.socksPort).arg(instance.httpPort));
    emitUiDataChanged();
}


bool ApplicationController::saveWarpServiceSettingsFromUi(int socksPort, int httpPort, bool autoStart)
{
    const Instance service = warpRuntimeAdapter();
    if (service.id.isNull()) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before configuring its service."));
        return false;
    }
    if (socksPort < 1 || socksPort > 45535 || httpPort < 1 || httpPort > 65535
        || socksPort == httpPort || socksPort + 20000 == httpPort) {
        emit operationCompleted(false, QStringLiteral("WARP SOCKS/HTTP ports must be valid, distinct, and leave room for the local API port."));
        return false;
    }
    const Instance* runtime = instanceRegistry_ ? instanceRegistry_->find(service.id) : nullptr;
    const bool running = runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed;
    if (running && (service.socksPort != socksPort || service.httpPort != httpPort)) {
        emit operationCompleted(false, QStringLiteral("Stop the WARP service before changing its proxy ports."));
        return false;
    }
    const bool portsUnchanged = service.socksPort == socksPort && service.httpPort == httpPort;
    if (!running || !portsUnchanged) {
        const PortPair requested{static_cast<quint16>(socksPort), static_cast<quint16>(httpPort),
            static_cast<quint16>(socksPort + 20000)};
        PortAllocator allocator;
        if (!allocator.reserveSpecific(requested, allManagedInstances(), service.id)) {
            emit operationCompleted(false, QStringLiteral("One or more requested WARP ports are already in use."));
            return false;
        }
    }
    settings_->setValue(QStringLiteral("warp/serviceSocksPort"), socksPort);
    settings_->setValue(QStringLiteral("warp/serviceHttpPort"), httpPort);
    settings_->setValue(QStringLiteral("warp/serviceAutoStart"), autoStart);
    settings_->sync();
    if (settings_->status() != QSettings::NoError) {
        emit operationCompleted(false, QStringLiteral("Unable to persist WARP service settings."));
        return false;
    }
    emit operationCompleted(true, running
        ? QStringLiteral("WARP settings saved.")
        : QStringLiteral("WARP settings saved; automatic startup applies on the next CoreDeck launch."));
    emitUiDataChanged();
    return true;
}



void ApplicationController::refreshWarpActiveEndpointFromUi()
{
    const Instance service = warpRuntimeAdapter();
    const CoreProcess* process = !service.id.isNull() && coreProcessManager_
        ? coreProcessManager_->find(service.id) : nullptr;
    if (!process || !process->isRunning()) {
        if (warpEndpointStatusTimer_) warpEndpointStatusTimer_->stop();
        warpEndpointStatusBusy_ = false;
        if (!warpActiveEndpoint_.isEmpty() || !warpEndpointHealth_.isEmpty()) {
            warpActiveEndpoint_.clear();
            warpEndpointHealth_.clear();
            emitUiDataChanged();
        }
        return;
    }
    if (!warpEndpointStatusTimer_) {
        warpEndpointStatusTimer_ = new QTimer(this);
        warpEndpointStatusTimer_->setInterval(10000);
        connect(warpEndpointStatusTimer_, &QTimer::timeout,
                this, &ApplicationController::refreshWarpActiveEndpointFromUi);
    }
    if (!warpEndpointStatusTimer_->isActive()) warpEndpointStatusTimer_->start();
    if (warpEndpointStatusBusy_) return;

    const QString secret = singBoxApiSecrets_.value(service.id);
    const int apiPort = static_cast<int>(service.socksPort) + 20000;
    if (secret.isEmpty() || apiPort < 1 || apiPort > 65535) return;

    warpEndpointStatusBusy_ = true;
    auto* manager = new QNetworkAccessManager(this);
    manager->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/proxies").arg(apiPort)));
    request.setRawHeader(QByteArrayLiteral("Authorization"), QByteArrayLiteral("Bearer ") + secret.toUtf8());
    request.setTransferTimeout(4000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    QNetworkReply* reply = manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, manager, reply, id = service.id] {
        QString selectedEndpoint;
        QVariantList endpointHealth;
        bool responseValid = false;
        if (reply->error() == QNetworkReply::NoError
            && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200) {
            const QByteArray payload = reply->read(64 * 1024 + 1);
            if (payload.size() <= 64 * 1024) {
                QJsonParseError parseError;
                const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
                if (parseError.error == QJsonParseError::NoError && document.isObject()) {
                    responseValid = true;
                    const QJsonObject proxies = document.object().value(QStringLiteral("proxies")).toObject();
                    const QString selectedTag = proxies.value(QStringLiteral("proxy")).toObject()
                        .value(QStringLiteral("now")).toString().trimmed();
                    const QSettings warpPrefs;
                    const bool autoMode = warpPrefs.value(QStringLiteral("warp/endpointMode"), QStringLiteral("auto"))
                        .toString().compare(QStringLiteral("auto"), Qt::CaseInsensitive) == 0;
                    QJsonArray candidates = autoMode ? QJsonDocument::fromJson(
                        warpPrefs.value(QStringLiteral("warp/autoEndpoints")).toString().toUtf8()).array() : QJsonArray{};
                    if (candidates.size() < 2) candidates = QJsonArray{};
                    for (int i = 0; i < candidates.size(); ++i) {
                        const QJsonObject candidate = candidates.at(i).toObject();
                        const QString tag = QStringLiteral("proxy-candidate-%1").arg(i);
                        const QJsonObject proxy = proxies.value(tag).toObject();
                        const QJsonArray history = proxy.value(QStringLiteral("history")).toArray();
                        const bool tested = !history.isEmpty();
                        const int latency = tested
                            ? history.first().toObject().value(QStringLiteral("delay")).toInt(-1) : -1;
                        const bool active = selectedTag == tag;
                        endpointHealth.append(QVariantMap{
                            {QStringLiteral("host"), candidate.value(QStringLiteral("host")).toString()},
                            {QStringLiteral("port"), candidate.value(QStringLiteral("port")).toInt()},
                            {QStringLiteral("tested"), tested},
                            {QStringLiteral("latencyMs"), latency},
                            {QStringLiteral("active"), active}
                        });
                        if (active) {
                            selectedEndpoint = QStringLiteral("%1:%2")
                                .arg(candidate.value(QStringLiteral("host")).toString())
                                .arg(candidate.value(QStringLiteral("port")).toInt());
                        }
                    }
                    if (selectedEndpoint.isEmpty() && !selectedTag.isEmpty())
                        selectedEndpoint = selectedTag;
                }
            }
        }
        const CoreProcess* current = coreProcessManager_ ? coreProcessManager_->find(id) : nullptr;
        if (responseValid && id == warpRuntimeAdapter().id && current && current->isRunning()
            && (warpActiveEndpoint_ != selectedEndpoint || warpEndpointHealth_ != endpointHealth)) {
            warpActiveEndpoint_ = selectedEndpoint;
            warpEndpointHealth_ = endpointHealth;
            emitUiDataChanged();
        }
        warpEndpointStatusBusy_ = false;
        reply->deleteLater();
        manager->deleteLater();
    });
}

void ApplicationController::checkWarpExitFromUi()
{
    const Instance service = warpRuntimeAdapter();
    if (service.id.isNull()) {
        warpExitError_ = QStringLiteral("Register a WARP device first.");
        emitUiDataChanged();
        return;
    }
    const CoreProcess* process = coreProcessManager_ ? coreProcessManager_->find(service.id) : nullptr;
    if (!process || !process->isRunning()) {
        warpExitError_ = QStringLiteral("Start the WARP service before checking its exit IP.");
        emitUiDataChanged();
        return;
    }
    if (warpExitCheckBusy_) return;
    warpExitCheckBusy_ = true;
    warpExitError_.clear();
    emitUiDataChanged();

    auto* network = new QNetworkAccessManager(this);
    network->setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), service.socksPort));
    QNetworkRequest request(QUrl(QStringLiteral("https://ipinfo.io/json")));
    request.setTransferTimeout(15000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, network, reply, id = service.id] {
        const QByteArray payload = reply->read(64 * 1024 + 1);
        QString error;
        QString ip;
        QString country;
        if (payload.size() > 64 * 1024) {
            error = QStringLiteral("WARP exit-check response exceeded the 64 KiB safety limit.");
        } else if (reply->error() != QNetworkReply::NoError) {
            error = QStringLiteral("Exit-IP request through the WARP SOCKS proxy failed: %1").arg(reply->errorString());
        } else {
            QJsonParseError parseError;
            const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
            if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                error = QStringLiteral("Exit-IP provider returned invalid JSON.");
            } else {
                const QJsonObject object = document.object();
                ip = object.value(QStringLiteral("ip")).toString().trimmed();
                country = object.value(QStringLiteral("country")).toString().trimmed();
                if (ip.isEmpty()) error = QStringLiteral("Exit-IP provider did not return an IP address.");
            }
        }
        if (id == warpRuntimeAdapter().id) {
            if (error.isEmpty()) {
                warpExitIp_ = ip;
                warpExitCountry_ = country;
                warpExitError_.clear();
            } else {
                warpExitError_ = error;
            }
        }
        warpExitCheckBusy_ = false;
        reply->deleteLater();
        network->deleteLater();
        emit operationCompleted(error.isEmpty(), error.isEmpty()
            ? QStringLiteral("WARP exit verified: %1%2").arg(ip, country.isEmpty() ? QString() : QStringLiteral(" · ") + country)
            : error);
        emitUiDataChanged();
    });
}


bool ApplicationController::saveWarpEndpointSettingsFromUi(const QString& mode, const QString& endpoint, int port,
                                                              const QString& vhttp, const QString& sni,
                                                              const QString& uri, int mtu)
{
    if (!warpManager_ || !warpManager_->isRegistered()) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before configuring its MASQUE endpoint."));
        return false;
    }
    const QString normalizedMode = mode.trimmed().toLower();
    const QString normalizedVhttp = vhttp.trimmed().toLower();
    if (normalizedMode != QStringLiteral("auto") && normalizedMode != QStringLiteral("manual")) {
        emit operationCompleted(false, QStringLiteral("Endpoint mode must be Auto or Manual."));
        return false;
    }
    if (normalizedVhttp != QStringLiteral("auto") && normalizedVhttp != QStringLiteral("h2")
        && normalizedVhttp != QStringLiteral("h3")) {
        emit operationCompleted(false, QStringLiteral("MASQUE transport must be Auto, HTTP/2, or HTTP/3."));
        return false;
    }
    if (port < 1 || port > 65535 || mtu < 576 || mtu > 16000) {
        emit operationCompleted(false, QStringLiteral("Endpoint port must be 1–65535 and MTU 576–16000."));
        return false;
    }
    if (normalizedMode == QStringLiteral("manual")) {
        QHostAddress address;
        if (!address.setAddress(endpoint.trimmed()) || address.isNull() || address.isMulticast()
            || address.isBroadcast() || address == QHostAddress::AnyIPv4 || address == QHostAddress::AnyIPv6
            || address.isLoopback() || address.isLinkLocal()) {
            emit operationCompleted(false, QStringLiteral("Manual MASQUE endpoint must be a public or private unicast IP address, not a hostname, loopback, link-local, or multicast address."));
            return false;
        }
    }
    static const QRegularExpression hostname(
        QStringLiteral("^(?=.{1,253}$)[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?(?:\\.[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*$"));
    if (!hostname.match(sni.trimmed()).hasMatch()) {
        emit operationCompleted(false, QStringLiteral("TLS SNI must be a valid DNS hostname."));
        return false;
    }
    const QUrl connectUri(uri.trimmed());
    if (!connectUri.isValid() || connectUri.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) != 0
        || connectUri.host().isEmpty() || !connectUri.userInfo().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("MASQUE CONNECT-IP URI must be a valid HTTPS URL without user information."));
        return false;
    }
    const Instance service = warpRuntimeAdapter();
    const Instance* runtime = !service.id.isNull() && instanceRegistry_ ? instanceRegistry_->find(service.id) : nullptr;
    if (runtime && runtime->state != InstanceState::Stopped && runtime->state != InstanceState::Failed) {
        emit operationCompleted(false, QStringLiteral("Stop the WARP service before changing its MASQUE endpoint."));
        return false;
    }
    settings_->setValue(QStringLiteral("warp/endpointMode"), normalizedMode);
    if (normalizedMode == QStringLiteral("manual")) {
        settings_->remove(QStringLiteral("warp/autoEndpoints"));
        settings_->remove(QStringLiteral("warp/autoEndpoint"));
        settings_->remove(QStringLiteral("warp/autoEndpointPort"));
        warpActiveEndpoint_.clear();
        warpEndpointHealth_.clear();
    }
    settings_->setValue(QStringLiteral("warp/manualEndpoint"), endpoint.trimmed());
    settings_->setValue(QStringLiteral("warp/manualEndpointPort"), port);
    settings_->setValue(QStringLiteral("warp/vhttp"), normalizedVhttp);
    settings_->setValue(QStringLiteral("warp/sni"), sni.trimmed());
    settings_->setValue(QStringLiteral("warp/uri"), connectUri.toString(QUrl::FullyEncoded));
    settings_->setValue(QStringLiteral("warp/mtu"), mtu);
    settings_->sync();
    if (settings_->status() != QSettings::NoError) {
        emit operationCompleted(false, QStringLiteral("Unable to persist WARP endpoint settings."));
        return false;
    }
    emit operationCompleted(true, QStringLiteral("WARP MASQUE endpoint settings saved. Restart the service to apply them."));
    emitUiDataChanged();
    return true;
}


QString ApplicationController::addWarpSocksHopToActiveProfileFromUi()
{
    const Instance service = warpRuntimeAdapter();
    if (service.id.isNull()) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before adding its SOCKS hop."));
        return {};
    }
    QUuid profileId = QUuid::fromString(activeProfileId_);
    if (profileId.isNull()) {
        const QList<Profile> profiles = profileRepository_ ? profileRepository_->profiles() : QList<Profile>{};
        if (!profiles.isEmpty()) profileId = profiles.first().id;
    }
    if (profileId.isNull() || !profileRepository_) {
        emit operationCompleted(false, QStringLiteral("Create or select a Profile before adding the WARP SOCKS hop."));
        return {};
    }
    const QList<Server> existing = profileRepository_->servers(profileId);
    int nextOrder = 0;
    for (const Server& server : existing) {
        nextOrder = qMax(nextOrder, server.sortOrder + 1);
        if (server.protocol.compare(QStringLiteral("socks"), Qt::CaseInsensitive) != 0) continue;
        const QJsonObject settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        if (settings.value(QStringLiteral("coreDeckInstanceId")).toString()
            == service.id.toString(QUuid::WithoutBraces)) {
            emit operationCompleted(true, QStringLiteral("This Profile already contains the WARP SOCKS5 hop."));
            return server.id.toString(QUuid::WithoutBraces);
        }
    }

    Server server;
    server.profileId = profileId;
    server.name = QStringLiteral("WARP MASQUE SOCKS5 Hop");
    server.protocol = QStringLiteral("socks");
    server.address = QStringLiteral("127.0.0.1");
    server.port = service.socksPort;
    server.sortOrder = nextOrder;
    server.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("version"), QStringLiteral("5")},
        {QStringLiteral("coreDeckInstanceId"), service.id.toString(QUuid::WithoutBraces)},
        {QStringLiteral("coreDeckInstanceName"), QStringLiteral("WARP Service")}
    }).toJson(QJsonDocument::Compact));
    if (!profileRepository_->saveServer(server)) {
        emit operationCompleted(false, QStringLiteral("Unable to add the WARP SOCKS5 hop: %1").arg(profileRepository_->lastError()));
        return {};
    }
    emit operationCompleted(true, QStringLiteral("WARP SOCKS5 hop added. Place it before your exit server in a Chain to route that exit through WARP."));
    emitUiDataChanged();
    return server.id.toString(QUuid::WithoutBraces);
}


QString ApplicationController::createWarpExitChainFromUi(const QString& exitServerId)
{
    const Instance service = warpRuntimeAdapter();
    if (service.id.isNull()) {
        emit operationCompleted(false, QStringLiteral("Register a WARP device before creating a WARP-first Chain."));
        return {};
    }
    const QUuid selectedExitId = QUuid::fromString(exitServerId);
    if (selectedExitId.isNull() || !profileRepository_) {
        emit operationCompleted(false, QStringLiteral("Select a valid exit server from the active Profile."));
        return {};
    }
    QUuid profileId = QUuid::fromString(activeProfileId_);
    if (profileId.isNull()) {
        const QList<Profile> profiles = profileRepository_->profiles();
        if (!profiles.isEmpty()) profileId = profiles.first().id;
    }
    if (profileId.isNull()) {
        emit operationCompleted(false, QStringLiteral("Create or select a Profile before creating a WARP-first Chain."));
        return {};
    }

    const QString hopIdText = addWarpSocksHopToActiveProfileFromUi();
    const QUuid hopId = QUuid::fromString(hopIdText);
    if (hopId.isNull()) return {};

    const QList<Server> servers = profileRepository_->servers(profileId);
    const auto exitIt = std::find_if(servers.cbegin(), servers.cend(),
        [&selectedExitId](const Server& server) { return server.id == selectedExitId; });
    if (exitIt == servers.cend()) {
        emit operationCompleted(false, QStringLiteral("The selected exit server does not belong to the active Profile."));
        return {};
    }
    if (exitIt->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0
        || exitIt->protocol.compare(QStringLiteral("masque"), Qt::CaseInsensitive) == 0
        || exitIt->id == hopId) {
        emit operationCompleted(false, QStringLiteral("Choose a non-Chain exit server; WARP itself is already the first hop."));
        return {};
    }

    const QList<QUuid> chainIds{hopId, exitIt->id};
    for (const Server& existing : servers) {
        if (existing.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0) continue;
        const QJsonObject existingSettings = QJsonDocument::fromJson(existing.settingsJson.toUtf8()).object();
        const QJsonArray existingHops = existingSettings.value(QStringLiteral("serverIds")).toArray();
        if (existingHops.size() == chainIds.size()
            && existingHops.at(0).toString() == hopId.toString(QUuid::WithoutBraces)
            && existingHops.at(1).toString() == exitIt->id.toString(QUuid::WithoutBraces)) {
            emit operationCompleted(true, QStringLiteral("This WARP-first Chain already exists."));
            return existing.id.toString(QUuid::WithoutBraces);
        }
    }

    int nextOrder = 0;
    for (const Server& server : servers) nextOrder = qMax(nextOrder, server.sortOrder + 1);
    QJsonArray hopArray;
    hopArray.append(hopId.toString(QUuid::WithoutBraces));
    hopArray.append(exitIt->id.toString(QUuid::WithoutBraces));
    Server chain;
    chain.profileId = profileId;
    chain.name = QStringLiteral("WARP → %1").arg(exitIt->name);
    chain.protocol = QStringLiteral("chain");
    chain.address = QStringLiteral("chain");
    chain.sortOrder = nextOrder;
    chain.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("serverIds"), hopArray}
    }).toJson(QJsonDocument::Compact));
    if (!profileRepository_->saveServer(chain)) {
        emit operationCompleted(false, QStringLiteral("Unable to save the WARP-first Chain: %1").arg(profileRepository_->lastError()));
        return {};
    }
    emit operationCompleted(true, QStringLiteral("WARP-first Chain created. The WARP SOCKS5 service is the ingress hop and %1 is the exit server.").arg(exitIt->name));
    emitUiDataChanged();
    return chain.id.toString(QUuid::WithoutBraces);
}


bool ApplicationController::verifiedSingBoxLxSelected() const
{
    if (!settings_ || !settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool())
        return false;
    const SingBoxAdapter adapter;
    const QString executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
    const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
    return runtime.valid && runtime.singBoxLx;
}

std::optional<Server> ApplicationController::ensureManagedWarpServer(const QUuid& profileId, QString* error)
{
    if (!profileRepository_ || profileId.isNull()) {
        if (error) *error = QStringLiteral("Assign a Profile to this Instance before enabling Cloudflare WARP.");
        return std::nullopt;
    }
    const QList<Server> existing = profileRepository_->servers(profileId);
    if (const auto found = instance_warp::findManagedWarpServer(existing))
        return found;

    const QVariantMap warp = warpManager_ ? warpManager_->status() : QVariantMap{};
    const QString accountType = warp.value(QStringLiteral("accountType")).toString().toLower();
    Server server;
    server.profileId = profileId;
    server.name = (accountType == QStringLiteral("limited") || accountType == QStringLiteral("unlimited"))
        ? QStringLiteral("Cloudflare WARP+") : QStringLiteral("Cloudflare WARP");
    server.protocol = QStringLiteral("masque");
    server.address = QStringLiteral("managed-warp");
    server.port = 443;
    int nextOrder = 0;
    for (const Server& item : existing)
        nextOrder = qMax(nextOrder, item.sortOrder + 1);
    server.sortOrder = nextOrder;
    server.settingsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("warpManaged"), true}
    }).toJson(QJsonDocument::Compact));
    if (!profileRepository_->saveServer(server)) {
        if (error) *error = QStringLiteral("Unable to add the managed Cloudflare WARP server to the Profile: %1").arg(profileRepository_->lastError());
        return std::nullopt;
    }
    return server;
}

bool ApplicationController::isInstanceWarpSupportedFromUi(const QString& instanceId) const
{
    const auto instance = findManagedInstance(QUuid(instanceId));
    if (!instance.has_value()) return false;
    const bool registered = warpManager_ && warpManager_->isRegistered();
    const auto eligibility = instance_warp::checkEligibility(*instance, registered, verifiedSingBoxLxSelected());
    return bool(eligibility);
}

bool ApplicationController::setInstanceWarpEnabledFromUi(const QString& instanceId, bool enabled)
{
    const QUuid id(instanceId);
    auto instanceOpt = findManagedInstance(id);
    if (!instanceOpt.has_value()) {
        emit operationCompleted(false, QStringLiteral("Instance not found"));
        return false;
    }
    Instance instance = instanceOpt.value();
    if (instance.coreType == CoreType::Tor) {
        emit operationCompleted(false, QStringLiteral("Tor settings are managed on the Tor service page."));
        return false;
    }
    if (instance.warpEnabled == enabled) {
        emit operationCompleted(true, enabled
            ? QStringLiteral("Cloudflare WARP is already enabled for %1.").arg(instance.name)
            : QStringLiteral("Cloudflare WARP is already disabled for %1.").arg(instance.name));
        return true;
    }

    const bool registered = warpManager_ && warpManager_->isRegistered();
    const auto eligibility = instance_warp::checkEligibility(instance, registered, verifiedSingBoxLxSelected());
    if (enabled && !eligibility) {
        emit operationCompleted(false, eligibility.error);
        return false;
    }

    if (enabled) {
        QString ensureError;
        const auto warpServer = ensureManagedWarpServer(instance.profileId, &ensureError);
        if (!warpServer.has_value()) {
            emit operationCompleted(false, ensureError);
            return false;
        }
    }

    instance.warpEnabled = enabled;
    if (!instanceRepository_->save(instance)) {
        emit operationCompleted(false, QStringLiteral("Unable to save the WARP switch: %1").arg(instanceRepository_->lastError()));
        return false;
    }

    const bool wasRunning = instanceRegistry_ && instanceRegistry_->find(id)
        && instanceRegistry_->find(id)->state == InstanceState::Running;
    if (wasRunning) restartInstance(id);

    emit operationCompleted(true, enabled
        ? QStringLiteral("Cloudflare WARP enabled for %1%2. Every outbound now dials through the managed WARP identity first.")
            .arg(instance.name, wasRunning ? QStringLiteral(" and the Instance was restarted") : QString())
        : QStringLiteral("Cloudflare WARP disabled for %1%2.")
            .arg(instance.name, wasRunning ? QStringLiteral(" and the Instance was restarted") : QString()));
    emitUiDataChanged();
    return true;
}

} // namespace coredeck
