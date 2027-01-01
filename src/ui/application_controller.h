#pragma once

#include "application/instance_registry.h"
#include "application/port_allocator.h"
#include "domain/instance.h"
#include "domain/profile.h"
#include "infrastructure/database_connection.h"
#include "infrastructure/instance_repository.h"
#include "infrastructure/profile_repository.h"
#include "infrastructure/storage_paths.h"
#include "infrastructure/tor_service_repository.h"
#include "runtime/core_process.h"
#include "runtime/core_process_manager.h"
#include "runtime/tor_bridge_scanner.h"
#include "runtime/tor_bridge_source_client.h"
#include "runtime/tor_control_client.h"
#include "runtime/warp_manager.h"
#include "runtime/warp_endpoint_scanner.h"
#include "application/instance_dependency_graph.h"
#include <QDate>
#include <optional>
#include <QDateTime>
#include <QJsonObject>
#include <QHash>
#include <QTimer>
#include <QFutureWatcher>
#include <QByteArray>
#include <QSet>
#include <QQueue>
#include <QPair>
#include <QPointer>
#include <QSharedPointer>
#include <QTemporaryDir>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QObject>
#include <QProcess>
#include <QThread>
#include <QSqlDatabase>
#include <QSettings>
#include <QUrl>
#include <QJSValue>
#include <memory>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace coredeck {

class LatencyProbe;

class ApplicationController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList instances READ instances NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantMap torService READ torService NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList servers READ servers NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList subscriptions READ subscriptions NOTIFY uiDataChanged)
    Q_PROPERTY(QString activeProfileId READ activeProfileId WRITE setActiveProfileId NOTIFY activeProfileIdChanged)
    Q_PROPERTY(int themeMode READ themeMode WRITE setThemeMode NOTIFY themeModeChanged)
    Q_PROPERTY(bool toolbarVisible READ toolbarVisible WRITE setToolbarVisible NOTIFY toolbarVisibleChanged)
    Q_PROPERTY(int toolbarStyle READ toolbarStyle WRITE setToolbarStyle NOTIFY toolbarStyleChanged)

    // Focused instance properties
    Q_PROPERTY(bool focusedInstanceRunning READ focusedInstanceRunning NOTIFY uiDataChanged)
    Q_PROPERTY(QString focusedInstanceName READ focusedInstanceName NOTIFY uiDataChanged)
    Q_PROPERTY(QString focusedInstanceId READ focusedInstanceId NOTIFY uiDataChanged)
    Q_PROPERTY(bool systemPrefersLight READ systemPrefersLight NOTIFY uiDataChanged)
    Q_PROPERTY(bool followSystem READ followSystem NOTIFY uiDataChanged)
    Q_PROPERTY(QString focusedInstanceCore READ focusedInstanceCore NOTIFY uiDataChanged)
    Q_PROPERTY(int focusedInstanceSocksPort READ focusedInstanceSocksPort NOTIFY uiDataChanged)
    Q_PROPERTY(int focusedInstanceHttpPort READ focusedInstanceHttpPort NOTIFY uiDataChanged)
    Q_PROPERTY(QString focusedInstanceState READ focusedInstanceState NOTIFY uiDataChanged)

    // Instance counts
    Q_PROPERTY(int stoppedInstancesCount READ stoppedInstancesCount NOTIFY uiDataChanged)
    Q_PROPERTY(int runningInstancesCount READ runningInstancesCount NOTIFY uiDataChanged)

    // Core availability
    Q_PROPERTY(bool xrayReady READ xrayReady NOTIFY uiDataChanged)
    Q_PROPERTY(bool singboxReady READ singboxReady NOTIFY uiDataChanged)

    // Theme settings
    Q_PROPERTY(QString currentTheme READ currentTheme NOTIFY uiDataChanged)
    Q_PROPERTY(QString currentAccent READ currentAccent NOTIFY uiDataChanged)

    // Selected profile
    Q_PROPERTY(QString selectedProfileName READ selectedProfileName NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList selectedProfileServers READ selectedProfileServers NOTIFY uiDataChanged)

    // Config editor
    Q_PROPERTY(QString configEditorJson READ configEditorJson NOTIFY uiDataChanged)
    Q_PROPERTY(bool configEditorValid READ configEditorValid NOTIFY uiDataChanged)
    Q_PROPERTY(QString configEditorStatus READ configEditorStatus NOTIFY uiDataChanged)
    Q_PROPERTY(bool configEditorCoreValid READ configEditorCoreValid NOTIFY uiDataChanged)
    Q_PROPERTY(QString configEditorCoreStatus READ configEditorCoreStatus NOTIFY uiDataChanged)
    Q_PROPERTY(bool configEditorPortsFree READ configEditorPortsFree NOTIFY uiDataChanged)
    Q_PROPERTY(QString configEditorPortsStatus READ configEditorPortsStatus NOTIFY uiDataChanged)
    Q_PROPERTY(bool configEditorChainValid READ configEditorChainValid NOTIFY uiDataChanged)
    Q_PROPERTY(QString configEditorChainStatus READ configEditorChainStatus NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantMap configEditorOutline READ configEditorOutline NOTIFY uiDataChanged)

    // App settings
    Q_PROPERTY(QVariantMap appSettings READ appSettings NOTIFY uiDataChanged)

public:
    explicit ApplicationController(QObject* parent = nullptr);
    ~ApplicationController() override;

    QVariantList instances() const;
    QVariantMap torService() const;
    QVariantList profiles() const;
    QVariantList servers() const;
    QVariantList subscriptions() const;

    QString activeProfileId() const;
    void setActiveProfileId(const QString& profileId);

    int themeMode() const; // 0=system, 1=light, 2=dark
    void setThemeMode(int mode);

    bool toolbarVisible() const;
    void setToolbarVisible(bool visible);

    int toolbarStyle() const; // Qt::ToolButtonStyle enum
    void setToolbarStyle(int style);

    // Focused instance properties
    bool focusedInstanceRunning() const;
    QString focusedInstanceName() const;
    QString focusedInstanceId() const;
    bool systemPrefersLight() const;
    bool followSystem() const;
    QString focusedInstanceCore() const;
    int focusedInstanceSocksPort() const;
    int focusedInstanceHttpPort() const;
    QString focusedInstanceState() const;

    // Instance counts
    int stoppedInstancesCount() const;
    int runningInstancesCount() const;

    // Core availability
    bool xrayReady() const;
    bool singboxReady() const;
    Q_INVOKABLE bool isCoreInstalled(int coreType) const;

    // Theme settings
    QString currentTheme() const;
    QString currentAccent() const;

    // Selected profile
    QString selectedProfileName() const;
    QVariantList selectedProfileServers() const;

    // Config editor
    QString configEditorJson() const;
    bool configEditorValid() const;
    QString configEditorStatus() const;
    bool configEditorCoreValid() const;
    QString configEditorCoreStatus() const;
    bool configEditorPortsFree() const;
    QString configEditorPortsStatus() const;
    bool configEditorChainValid() const;
    QString configEditorChainStatus() const;
    QVariantMap configEditorOutline() const;

    // App settings
    QVariantMap appSettings() const;

    // Instance management
    Q_INVOKABLE QStringList supportedServerProtocolsFromUi() const;
    void addInstance();
    QString createInstanceWithSettings(const QString& name, const QString& coreType, int socksPort, int httpPort, const QString& profileId, const QString& serverId, int logLevel, bool autoStart);
    void removeInstance(const QUuid& instanceId);
    void duplicateInstance(const QUuid& instanceId);
    void startInstance(const QUuid& instanceId);
    void stopInstance(const QUuid& instanceId);
    void restartInstance(const QUuid& instanceId);
    void toggleAutoStart(const QUuid& instanceId);
    void startAllInstances();
    void stopAllInstances();
    QVariantMap getInstanceDetails(const QUuid& instanceId) const;

    // Instance management (UI variants)
    void addInstanceFromUi();
    Q_INVOKABLE QString createInstanceWithSettingsFromUi(const QString& name, const QString& coreType, int socksPort, int httpPort, const QString& profileId, const QString& serverId, int logLevel, bool autoStart);
    Q_INVOKABLE void removeInstanceFromUi(const QString& instanceId);
    void duplicateInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE void startInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE void stopInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE void restartInstanceFromUi(const QString& instanceId);
    void toggleAutoStartFromUi(const QString& instanceId);
    Q_INVOKABLE void startAllInstancesFromUi();
    Q_INVOKABLE void stopAllInstancesFromUi();
    Q_INVOKABLE QVariantMap getInstanceDetailsFromUi(const QString& instanceId) const;
    Q_INVOKABLE void openConfigEditorFromUi(const QString& instanceId, const QString& mode);
    Q_INVOKABLE bool validateInstancePortsFromUi(const QString& instanceId, int socksPort, int httpPort);
    Q_INVOKABLE bool saveInstanceSettingsAndServerFromUi(const QString& instanceId, const QString& name, const QString& profileId, const QString& coreType, int socksPort, int httpPort, int logLevel, bool autoStart, const QString& serverId, bool restartAfterSave);
    Q_INVOKABLE bool importConcordProfileFromUi(const QString& instanceId, const QUrl& fileUrl);
    Q_INVOKABLE QVariantMap warpStatusFromUi() const;
    Q_INVOKABLE void scanWarpEndpointsFromUi(const QString& candidateText);
    Q_INVOKABLE bool autoSelectFastestWarpEndpointFromUi();
    Q_INVOKABLE void cancelWarpEndpointScanFromUi();
    Q_INVOKABLE bool applyWarpScannedEndpointFromUi(const QString& host, int port);
    Q_INVOKABLE void startWarpServiceFromUi();
    Q_INVOKABLE void stopWarpServiceFromUi();
    Q_INVOKABLE void checkWarpExitFromUi();
    Q_INVOKABLE bool saveWarpServiceSettingsFromUi(int socksPort, int httpPort, bool autoStart);
    Q_INVOKABLE bool saveWarpEndpointSettingsFromUi(const QString& mode, const QString& endpoint, int port, const QString& vhttp, const QString& sni, const QString& uri, int mtu);
    Q_INVOKABLE void registerWarpDeviceFromUi(const QString& proxyInstanceId, bool termsAccepted);
    Q_INVOKABLE void refreshWarpDeviceFromUi(const QString& proxyInstanceId);
    Q_INVOKABLE void setWarpLicenseFromUi(const QString& license, const QString& proxyInstanceId);
    Q_INVOKABLE void removeWarpDeviceFromUi(const QString& proxyInstanceId);
    Q_INVOKABLE QString addWarpServerToActiveProfileFromUi();
    Q_INVOKABLE bool setInstanceWarpEnabledFromUi(const QString& instanceId, bool enabled);
    Q_INVOKABLE bool isInstanceWarpSupportedFromUi(const QString& instanceId) const;
    Q_INVOKABLE QString addWarpSocksHopToActiveProfileFromUi();
    Q_INVOKABLE QString createWarpExitChainFromUi(const QString& exitServerId);

    // Profile management
    void addProfile();
    Q_INVOKABLE void removeProfile(const QString& profileId);
    void duplicateProfile(const QString& profileId);
    void renameProfile(const QString& profileId, const QString& newName);
    QVariantMap getProfileDetails(const QString& profileId) const;

    Q_INVOKABLE QString createProfileFromUi(const QString& name);
    Q_INVOKABLE QString createProfileWithSubscriptionFromUi(const QString& name, const QString& subscriptionUrl, int intervalMinutes);
    Q_INVOKABLE QString manualProfileTargetFromUi(const QString& requestedProfileId);
    void exportProfileFromUi(const QString& profileId, const QUrl& fileUrl);
    Q_INVOKABLE void renameProfileFromUi(const QString& profileId, const QString& newName);
    QVariantMap getProfileDetailsFromUi(const QString& profileId) const;
    QString getProfileName(const QString& profileId) const;

    // Server management
    void addServer(const QString& profileId, const QString& protocol = "vless");
    void removeServer(const QString& profileId, const QString& serverId);
    Q_INVOKABLE void importServers(const QString& profileId, const QString& shareLinks);
    Q_INVOKABLE int importWireGuardConfigFromUi(const QString& profileId, const QString& content, const QString& awgVersion, const QString& sourceName);
    Q_INVOKABLE void importXrayConfig(const QString& profileId, const QString& jsonText);
    Q_INVOKABLE void importXrayConfigFromFile(const QString& profileId, const QUrl& fileUrl);
    void pinServer(const QString& profileId, const QString& serverId, bool pinned);
    void toggleServerEnabled(const QString& profileId, const QString& serverId, bool enabled);
    Q_INVOKABLE QVariantMap serverDetailsFromUi(const QString& profileId, const QString& serverId) const;
    Q_INVOKABLE bool saveRoutingFromUi(const QString& instanceId, const QString& rulesJson, const QString& dnsJson);
    Q_INVOKABLE bool saveOptionsFromUi(const QString& instanceId, const QString& optionsJson);
    Q_INVOKABLE QString createTorServiceFromUi();
    Q_INVOKABLE void startTorServiceFromUi();
    Q_INVOKABLE void stopTorServiceFromUi();
    Q_INVOKABLE bool saveTorServiceSettingsFromUi(int socksPort, int httpPort, bool autoStart, const QString& optionsJson);
    void scanTorBridges(const QStringList& bridgeLines);
    Q_INVOKABLE void scanTorBridgesFromUi(const QString& newlineSeparatedBridgeLines);
    Q_INVOKABLE void cancelTorBridgeScan();
    Q_INVOKABLE void fetchTorBridgeSource(const QString& transport, const QString& category, const QString& ipVersion);
    Q_INVOKABLE void cancelTorBridgeSourceFetch();
    Q_INVOKABLE void requestTorNewIdentityFromUi(const QString& instanceId);
    Q_INVOKABLE QStringList prioritizeTorBridgeCandidatesFromUi(
        const QVariantList& probeResults, const QStringList& fallbackLines) const;
    Q_INVOKABLE void smartConnectTorFromUi(const QString& instanceId, const QStringList& candidates);
    Q_INVOKABLE void setClipboardTextFromUi(const QString& text);
    Q_INVOKABLE QString clipboardTextFromUi() const;
    // Sends one GET through the instance's own SOCKS port, so the answer shows what the world sees after the instance.
    Q_INVOKABLE void fetchThroughInstance(int requestId, const QString& instanceId, const QString& url, const QString& headersJson);
    Q_INVOKABLE QString timeInZone(const QString& ianaZone) const;
    Q_INVOKABLE void cancelTestsFromUi();
    Q_INVOKABLE QString testProgressFromUi() const;
    int serverCountFromUi(const QString& profileId) const;
    Q_INVOKABLE void setFavoriteFromUi(const QString& profileId, const QString& serverId, bool favorite);
    Q_INVOKABLE void setServerPinnedFromUi(const QString& profileId, const QString& serverId, bool pinned);
    Q_INVOKABLE void reorderPinnedServersFromUi(const QString& profileId, const QStringList& orderedServerIds);
    Q_INVOKABLE void testServerLatency(const QString& profileId, const QString& serverId);
    void testServerTunnel(const QString& profileId, const QString& serverId);
    Q_INVOKABLE void testServerTunnelFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE void testServerSpeedFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE QVariantList serverTestHistoryFromUi(const QString& serverId, int limit = 100) const;
    void testAllServerLatencies(const QString& profileId);
    void testAllServerTunnels(const QString& profileId);
    Q_INVOKABLE QVariantList getProfileServers(const QString& profileId) const;
    Q_INVOKABLE QVariantMap getAllProfileServersFromUi() const;
    QVariantMap getServerDetails(const QString& profileId, const QString& serverId) const;

    Q_INVOKABLE void addServerFromUi(const QString& profileId, const QString& protocol, const QString& name, const QString& address, int port, const QString& settingsJson);
    Q_INVOKABLE void updateServerFromUi(const QString& profileId, const QString& serverId, const QVariantMap& serverData);
    void importServersFromUi(const QString& profileId, const QVariantList& servers);
    Q_INVOKABLE void removeServerFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE QString autoSelectBestServerForInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE QString autoSelectBestWarpExitForInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE void cancelAutoSelectBestServerForInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE QVariantMap serverDeletionImpactFromUi(const QString& profileId, const QString& serverId) const;
    Q_INVOKABLE void removeDuplicateServersFromUi(const QString& profileId);
    Q_INVOKABLE void removeTestedInvalidServersFromUi(const QString& profileId);
    Q_INVOKABLE void toggleServerEnabledFromUi(const QString& profileId, const QString& serverId, bool enabled);
    void pinServerFromUi(const QString& profileId, const QString& serverId, bool pinned);
    void toggleServerPinnedFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE void duplicateServerFromUi(const QString& profileId, const QString& serverId);
    void moveServerFromUi(const QString& profileId, const QString& serverId, const QString& direction);
    void moveServerToProfileFromUi(const QString& sourceProfileId, const QString& serverId, const QString& targetProfileId);
    void assignServerToInstanceFromUi(const QString& profileId, const QString& serverId, const QString& instanceId);
    Q_INVOKABLE bool selectServerForInstanceFromUi(const QString& instanceId, const QString& serverId);
    Q_INVOKABLE void copyServerToClipboardFromUi(const QString& profileId, const QString& serverId);
    QVariantMap getServerDetailsFromUi(const QString& profileId, const QString& serverId) const;
    QVariantList getProfileServersFromUi(const QString& profileId) const;
    void testServerFromUi(const QString& profileId, const QVariantMap& config, const QJSValue& callback);
    Q_INVOKABLE void testAllServerLatenciesFromUi(const QString& profileId);
    Q_INVOKABLE void testAllServerTunnelsFromUi(const QString& profileId);

    // Subscription management
    void addSubscription(const QString& profileId);
    void removeSubscription(const QString& profileId, const QString& subscriptionId);
    void refreshSubscription(const QString& profileId, const QString& subscriptionId);
    void refreshAllSubscriptions(const QString& profileId);
    void toggleSubscriptionEnabled(const QString& profileId, const QString& subscriptionId, bool enabled);
    Q_INVOKABLE QVariantList getProfileSubscriptions(const QString& profileId) const;

    Q_INVOKABLE void addSubscriptionFromUi(const QString& profileId);
    Q_INVOKABLE void addSubscriptionFromUi(const QString& profileId, const QString& name, const QString& url, int intervalMinutes);
    Q_INVOKABLE void updateSubscriptionFromUi(const QString& profileId, const QString& subscriptionId, const QString& name, const QString& url, int intervalMinutes);
    Q_INVOKABLE void removeSubscriptionFromUi(const QString& profileId, const QString& subscriptionId);
    Q_INVOKABLE void refreshSubscriptionFromUi(const QString& profileId, const QString& subscriptionId);
    void refreshAllSubscriptionsFromUi(const QString& profileId);
    void refreshProfileSubscriptionsFromUi(const QString& profileId);
    void toggleSubscriptionEnabledFromUi(const QString& profileId, const QString& subscriptionId, bool enabled);
    QVariantList getProfileSubscriptionsFromUi(const QString& profileId) const;

    // Chain builder

    Q_INVOKABLE bool saveChainFromUi(const QString& profileId, const QString& chainName, const QVariantList& hops, const QString& editingChainId);
    QVariantList getProfileServersForChain(const QString& profileId) const;

    // Config editor
    void editRawConfigFromUi(const QString& instanceId);
    Q_INVOKABLE void setConfigEditorTextFromUi(const QString& text);
    Q_INVOKABLE QString getConfigEditorTextFromUi() const;
    Q_INVOKABLE void importConfigEditorFromUi(const QUrl& fileUrl);
    Q_INVOKABLE void exportConfigEditorFromUi(const QUrl& fileUrl);
    void copyConfigEditorToClipboardFromUi();
    Q_INVOKABLE bool saveConfigEditorFromUi(bool restart);
    Q_INVOKABLE void discardConfigOverrideFromUi();
    Q_INVOKABLE void validateConfigEditorFromUi();
    Q_INVOKABLE void validateConfigEditorWithCoreFromUi();

    // Profile routing/DNS
    Q_INVOKABLE QVariantMap getProfileRoutingDns(const QString& profileId) const;
    Q_INVOKABLE bool saveProfileRoutingDns(const QString& profileId, const QVariantMap& config);

    // Backup/Restore
    void backupData();
    void restoreData();
    Q_INVOKABLE bool restoreDataFromFile(const QString& filePath);
    Q_INVOKABLE void backupDataFromUi();
    Q_INVOKABLE void restoreDataFromUi();

    // Core management
    void installCore(int coreType); // 0=Xray, 1=SingBox
    QVariantMap getCoreStatus() const;
    Q_INVOKABLE void installCoreFromUi(int coreType); // 0=Xray, 1=SingBox
    Q_INVOKABLE void setSingBoxLxEnabledFromUi(bool enabled);
    Q_INVOKABLE QVariantMap getCoreStatusFromUi() const;
    bool saveTorCoreSettingsFromUi(int socksPort, int httpPort, bool autoStart, const QString& optionsJson);
    bool saveTorRuntimeOptionsFromUi(const QString& optionsJson);
    Q_INVOKABLE void setTorTransportPathFromUi(const QString& transport, const QUrl& fileUrl);
    Q_INVOKABLE void saveTorTransportSelectionFromUi(const QStringList& transports);
    Q_INVOKABLE void setCustomCorePathFromUi(int coreType, const QUrl& fileUrl);
    Q_INVOKABLE void clearCustomCorePathFromUi(int coreType);
    Q_INVOKABLE void importTorBundleFromUi(const QUrl& folderUrl);

    // Logs
    QString getInstanceLogs(const QUuid& instanceId, int maxLines = 1000) const;
    QString getAccessLogs(const QUuid& instanceId, int maxLines = 1000) const;
    QString getAppLogs(int maxLines = 1000) const;
    Q_INVOKABLE QString getInstanceLogsFromUi(const QString& instanceId, int maxLines = 1000) const;
    QString getAccessLogsFromUi(const QString& instanceId, int maxLines = 1000) const;
    Q_INVOKABLE QString getAppLogsFromUi(int maxLines = 1000) const;
    Q_INVOKABLE void clearLogsFromUi(const QString& instanceId, const QString& tab);
    Q_INVOKABLE void exportLogsFromUi(const QString& instanceId, const QString& tab, const QUrl& fileUrl);

    // Settings
    QVariantMap getSettings() const;
    void setSetting(const QString& key, const QVariant& value);
    QVariantMap getSettingsFromUi() const;
    void setSettingFromUi(const QString& key, const QVariant& value);
    Q_INVOKABLE void setAppearancePreferenceFromUi(const QString& key, const QVariant& value);
    Q_INVOKABLE void setAppearancePreferencesFromUi(const QVariantMap& values);
    void applyThemeFromUi();
    void exportThemeTokensFromUi(const QUrl& fileUrl, const QString& json);
    void importThemeFromUi(const QUrl& fileUrl);

    // Traffic/Statistics
    QVariantList getTrafficData() const;
    void refreshTrafficData();
    QVariantList getTrafficDataFromUi() const;
    void refreshTrafficDataFromUi();

    // Utility
    Q_INVOKABLE QString getVersion() const;
    Q_INVOKABLE QString qtRuntimeVersion() const;
    void openExternalUrl(const QString& url);
    QString getVersionFromUi() const;
    void openExternalUrlFromUi(const QString& url);
    QVariantMap parseShareLink(const QString& link) const;

    // Instance selection
    Q_INVOKABLE void selectInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE void selectProfileForInstanceFromUi(const QString& profileId);
    Q_INVOKABLE void selectProfileForInstanceFromUi(const QString& instanceId, const QString& profileId);

signals:
    void proxyFetchFinished(int requestId, bool ok, int status, const QString& body);
    void uiDataChanged();
    void activeProfileIdChanged();
    void themeModeChanged();
    void toolbarVisibleChanged();
    void toolbarStyleChanged();
    void instanceStateChanged(const QUuid& instanceId, int state);
    void instanceTrafficUpdated(const QUuid& instanceId, quint64 up, quint64 down);
    void logMessage(const QString& message, int level); // level: 0=info, 1=warning, 2=error
    void operationCompleted(bool success, const QString& message);
    void autoSelectionProgress(const QString& instanceId, int completed, int total, const QString& serverName);
    void autoSelectionFinished(const QString& instanceId, bool success, const QString& message, const QString& selectedServerId);
    void networkFingerprintChanged(const QString& fingerprint);
    void restoreRequested();
    void torBridgeScanProgress(int completed, int total);
    void torBridgeResult(const QVariantMap& result);
    void torBridgeScanFinished(int reachable, int total, bool cancelled);
    void torBridgeSourceFetched(const QStringList& lines, const QString& source, const QString& error);
    void torBridgeSourceProgress(const QString& status);
    void torIdentityFinished(const QString& instanceId, bool success, const QString& message);
    void torSmartConnectFinished(const QString& instanceId, bool success, const QString& message);
    void torBootstrapChanged(const QUuid& instanceId, int percent);

private slots:
    void onCoreProcessStateChanged(const QUuid& instanceId, InstanceState state);
    void onCoreProcessLog(const QUuid& instanceId, const QString& message);
    void onCoreProcessError(const QUuid& instanceId, const QString& error);
    void onCoreProcessFinished(const QUuid& instanceId, int exitCode, QProcess::ExitStatus exitStatus);
    void refreshModels();
    void processLatencyQueue();
    int bulkRemove(const QString& profileId, const QList<QUuid>& ids);
    void checkSubscriptionAutoRefresh();
    void refreshProcessStats();

private:
    TorControlClient* torControlClientFor(const QUuid& instanceId);
    [[nodiscard]] std::optional<Instance> findManagedInstance(const QUuid& instanceId) const;
    [[nodiscard]] QList<Instance> allManagedInstances() const;
    bool saveManagedInstance(const Instance& instance);
    bool validateInstanceForPersistence(const Instance& instance, QString* error) const;
    bool migrateLegacyTorInstances();
    bool stopDependentInstances(const QUuid& upstreamInstanceId);
    void advanceTorSmartConnect(const QUuid& instanceId);
    void armTorSmartConnectAttempt(const QUuid& instanceId);
    void verifyTorSocksRoute(const QUuid& instanceId);
    void onTorSocksVerificationFinished(int requestId, bool ok, int status, const QString& body);
    // Data preparation helpers
    QVariantList prepareInstancesModel() const;
    QVariantList prepareProfilesModel() const;
    QVariantList prepareServersModel() const;
    QVariantList prepareSubscriptionsModel() const;
    QVariantMap prepareInstanceMap(const Instance& instance, const QString& profileName, const QVariantMap& selectedServer) const;
    QVariantMap prepareProfileMap(const Profile& profile, const QVariantMap& statistics, const QList<Instance>& instances) const;
    QVariantMap prepareServerMap(const Server& server) const;
    QVariantMap prepareSubscriptionMap(const Subscription& subscription, int serverCount) const;

    // Instance operations
    bool validateInstanceConfig(const Instance& instance, QString* error) const;
    void applyInstanceProfile(const QUuid& instanceId, const QString& profileId);
    void startInstanceCore(const QUuid& instanceId);
    bool stopInstanceCore(const QUuid& instanceId, bool stopDependents = true);

    // Profile/Server/Subscription operations
    QString generateUniqueProfileName(const QString& baseName) const;
    QString generateUniqueServerName(const QString& baseName, const QString& profileId) const;

    // Latency testing
    void runServerProbe(const QString& profileId, const QString& serverId, bool speedTest, std::function<void()> completion = {}, CoreType preferredCore = CoreType::External);
    void processNextTunnelTest();
    void enqueueLatencyTest(const QString& profileId, const QString& serverId);
    void processNextLatencyTest();

    // Traffic statistics
    void fetchInstanceStats(const QUuid& instanceId);
    void onStatsReady(const QUuid& instanceId, const QByteArray& data);

    // Requests routed strictly through an Instance's local SOCKS5 inbound.
    void fetchThroughInstanceAttempt(int requestId, const QString& instanceId,
                                     const QUrl& url, const QJsonObject& headers,
                                     const QString& user, const QString& pass, int attempt);

    // Backup/Restore
    QString getBackupDirectory() const;
    bool performBackup(const QString& filePath, QString* error);
    bool performRestore(const QString& filePath, QString* error);

    // Core management
    QString getManagedCorePath(int coreType) const;
    // Config editor state
    QString configEditorInstanceId_;
    QString configEditorMode_;
    QString configEditorText_;
    QVariantMap configEditorOutline_;
    bool configEditorValid_;
    QString configEditorStatus_;
    bool configEditorCoreValid_;
    QString configEditorCoreStatus_;
    bool configEditorPortsFree_;
    QString configEditorPortsStatus_;
    bool configEditorChainValid_;
    QString configEditorChainStatus_;

    // Helpers
    // Verified sing-box-lx runtime presence (WARP MASQUE requirement).
    [[nodiscard]] bool verifiedSingBoxLxSelected() const;
    [[nodiscard]] std::optional<Server> ensureManagedWarpServer(const QUuid& profileId, QString* error);
    [[nodiscard]] Instance warpRuntimeAdapter() const;
    QString autoSelectBestServerForInstance(const QString& instanceId, bool warpOnly);
    void startWarpServiceCore();
    void refreshWarpActiveEndpointFromUi();
    void loadSettings();
    void saveSettings();
    void emitUiDataChanged();
    void updateFocusedInstanceProperties();
    void reportProfileReadError() const;

    // Non-null while an asynchronous core installation is in flight.
    QFutureWatcherBase* coreInstallWatcher_ = nullptr;

    // Members
    std::unique_ptr<DatabaseConnection> db_;
    std::unique_ptr<InstanceRepository> instanceRepository_;
    std::unique_ptr<TorServiceRepository> torServiceRepository_;
    std::unique_ptr<ProfileRepository> profileRepository_;
    mutable QString lastReportedProfileReadError_;
    std::unique_ptr<InstanceRegistry> instanceRegistry_;
    QHash<QUuid, QSharedPointer<QTemporaryDir>> instanceConfigDirectories_;
    std::unique_ptr<CoreProcessManager> coreProcessManager_;
    std::unique_ptr<WarpManager> warpManager_;
    std::unique_ptr<WarpEndpointScanner> warpEndpointScanner_;
    QString warpExitIp_;
    QString warpExitCountry_;
    QString warpExitError_;
    QString warpActiveEndpoint_;
    QVariantList warpEndpointHealth_;
    bool warpExitCheckBusy_{false};
    bool warpEndpointStatusBusy_{false};
    QTimer* warpEndpointStatusTimer_{nullptr};
    TorBridgeScanner* torBridgeScanner_{nullptr};
    QThread* torBridgeScannerThread_{nullptr};
    std::unique_ptr<TorBridgeSourceClient> torBridgeSourceClient_;
    QHash<QUuid, TorControlClient*> torControlClients_;

    QSettings* settings_;
    QString activeProfileId_;
    QString focusedInstanceId_;
    int themeMode_{0};
    bool toolbarVisible_{true};
    bool followSystem_{false};
    int toolbarStyle_{0}; // Qt::ToolButtonFollowStyle

    // Runtime state
    QHash<QString, QVariantMap> instanceDetailsCache_;
    QHash<QUuid, QPair<quint64, quint64>> trafficCounters_;
    QHash<QUuid, QPair<quint64, quint64>> trafficCoreCounters_;
    QDate dailyTrafficDate_;
    QPair<quint64, quint64> dailyTrafficTotals_{0, 0};
    QHash<QUuid, QNetworkReply*> trafficReplies_;
    QHash<QUuid, QByteArray> trafficBuffers_;
    QHash<QUuid, int> trafficStreamFailures_;
    QHash<QUuid, QString> singBoxApiSecrets_;
    QHash<QUuid, int> torBootstrapPercent_;
    QHash<QUuid, QString> torVerifiedExitIps_;
    QHash<int, QUuid> torSocksVerificationRequests_;
    QHash<QUuid, int> torSocksVerificationRequestByInstance_;
    QHash<QUuid, int> torSocksVerificationAttempts_;
    QSet<QUuid> torSocksVerificationScheduled_;
    int nextTorSocksVerificationRequestId_{-1};
    QSet<QUuid> autoSelectionInProgress_;
    QSet<QUuid> autoSelectionCancelRequested_;
    QTimer* networkFingerprintTimer_{nullptr};
    QString lastNetworkFingerprint_;
    QSet<QUuid> pendingDependencyStarts_;
    QHash<QUuid, QUuid> pendingDependencyIds_;
    QHash<QUuid, QStringList> torSmartConnectCandidates_;
    QHash<QUuid, int> torSmartConnectIndex_;
    QHash<QUuid, int> torSmartConnectGeneration_;
    QSet<QUuid> torSmartConnectRestartPending_;

    // Latency testing
    QQueue<std::pair<QString, QString>> latencyQueue_; // profileId, serverId
    QQueue<QPair<QString, QString>> tunnelTestQueue_;
    bool tunnelBatchActive_{false};
    QSet<LatencyProbe*> latencyActiveProbes_;
    QHash<QUuid, qint64> tcpLatencyMs_;
    QHash<QUuid, qint64> realLatencyMs_;
    QString latencyProfileId_;
    int latencyTotal_{0};
    int latencyCompleted_{0};
    bool latencyBatchActive_{false};
    QHash<QUuid, Server> latencyTargets_;
    bool uiUpdatePending_{false};

    // Crash recovery
    QHash<QUuid, int> crashRestartAttempts_;

    // Subscription auto-refresh
    QTimer* subscriptionRefreshTimer_{nullptr};

    // Process stats (CPU/Memory)
    QTimer* processStatsTimer_{nullptr};
    QHash<QUuid, double> instanceCpuPercent_;
    QHash<QUuid, quint64> instanceMemoryBytes_;
};

} // namespace coredeck