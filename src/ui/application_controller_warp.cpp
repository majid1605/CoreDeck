#include "ui/application_controller.h"

#include "core/singbox_adapter.h"
#include "core/singbox_runtime_info.h"

#include <QJsonDocument>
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
    const bool runtimeSelected = settings_ &&
        settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool();
    status.insert(QStringLiteral("runtimeSelected"), runtimeSelected);
    bool runtimeVerified = false;
    QString runtimeVersion;
    if (runtimeSelected) {
        const SingBoxAdapter adapter;
        const QString executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
        const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
        runtimeVerified = runtime.valid && runtime.singBoxLx;
        runtimeVersion = runtime.version;
        if (!runtimeVerified && status.value(QStringLiteral("error")).toString().isEmpty())
            status.insert(QStringLiteral("error"), runtime.error);
    }
    status.insert(QStringLiteral("runtimeVerified"), runtimeVerified);
    status.insert(QStringLiteral("runtimeVersion"), runtimeVersion);
    return status;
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
    if (!resolveWarpProxyPort(proxyInstanceId, instanceRegistry_.get(), &proxyPort, &error)) {
        emit operationCompleted(false, error);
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

} // namespace coredeck
