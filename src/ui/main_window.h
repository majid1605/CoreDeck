#pragma once
#include "application/instance_registry.h"
#include "infrastructure/database_connection.h"
#include "infrastructure/instance_repository.h"
#include "infrastructure/profile_repository.h"
#include "runtime/core_process_manager.h"
#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QByteArray>
#include <QSet>
#include <QQueue>
#include <QPair>
#include <QMainWindow>
#include <QPointer>
#include <QWindow>
#include <QStringList>
#include <QVariantList>
class QProcess;
class QThread;
class QResizeEvent;
#include <memory>
class QNetworkAccessManager;
class QNetworkReply;
class QComboBox;
class QTabWidget;
class QTableWidget;
class QLabel;
class QLineEdit;
class QGridLayout;
class QScrollArea;
class QListWidget;
class QPlainTextEdit;
namespace coredeck {
class LatencyProbe;
class MainWindow final:public QMainWindow{
    Q_OBJECT
    Q_PROPERTY(QVariantList instances READ dashboardInstances NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList profiles READ dashboardProfiles NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList selectedProfileServers READ selectedProfileServers NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList selectedProfileSubscriptions READ selectedProfileSubscriptions NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList selectedPinnedServers READ selectedPinnedServers NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantMap dashboardTraffic READ dashboardTraffic NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantMap dashboardDailyTraffic READ dashboardDailyTraffic NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantList coreExecutables READ coreExecutables NOTIFY uiDataChanged)
    Q_PROPERTY(QString recentEvents READ recentEvents NOTIFY uiDataChanged)
    Q_PROPERTY(QString currentTheme READ currentTheme NOTIFY uiDataChanged)
    Q_PROPERTY(QString currentAccent READ currentAccent NOTIFY uiDataChanged)
    Q_PROPERTY(bool systemPrefersLight READ systemPrefersLight NOTIFY uiDataChanged)
    Q_PROPERTY(QString selectedProfileName READ selectedProfileName NOTIFY uiDataChanged)
    Q_PROPERTY(QString selectedProfileId READ selectedProfileId NOTIFY uiDataChanged)
    Q_PROPERTY(QString selectedInstanceId READ selectedInstanceId NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantMap appSettings READ appSettings NOTIFY uiDataChanged)
    Q_PROPERTY(QVariantMap selectedInstanceData READ selectedInstanceData NOTIFY uiDataChanged)
    Q_PROPERTY(QString configEditorJson READ configEditorJson NOTIFY uiDataChanged)
    Q_PROPERTY(QString configEditorStatus READ configEditorStatus NOTIFY uiDataChanged)
    Q_PROPERTY(QString configEditorMode READ configEditorMode NOTIFY uiDataChanged)
    Q_PROPERTY(QString coreManagerStatus READ coreManagerStatus NOTIFY uiDataChanged)
    Q_PROPERTY(QString dnsRoutingStatus READ dnsRoutingStatus NOTIFY uiDataChanged)
    Q_PROPERTY(QString proxyChainStatus READ proxyChainStatus NOTIFY uiDataChanged)
public:
    Q_INVOKABLE QVariantList dashboardInstances() const;
    Q_INVOKABLE void selectServerForInstanceFromUi(const QString& instanceId, const QString& serverId);
    Q_INVOKABLE QVariantList dashboardProfiles() const;
    QVariantList selectedProfileServers() const;
    QVariantList selectedProfileSubscriptions() const;
    QVariantList selectedPinnedServers() const;
    QVariantMap dashboardTraffic() const;
    QVariantMap dashboardDailyTraffic() const;
    QVariantList coreExecutables() const;
    QString recentEvents() const;
    QString currentTheme() const;
    QString currentAccent() const;
    bool systemPrefersLight() const;
    Q_INVOKABLE void setAccentFromUi(const QString& accent);
    Q_INVOKABLE void setThemeFromUi(const QString& theme);
    Q_INVOKABLE bool importThemeFromFile(const QString& path);
    Q_INVOKABLE void openCoreManagerDialogFromUi();
    Q_INVOKABLE bool saveCorePathsFromUi(const QString& xrayPath, const QString& singBoxPath);
    Q_INVOKABLE bool reorderPinnedServersFromUi(const QVariantList& orderedIds);
    QString selectedProfileName() const;
    QString selectedProfileId() const;
    QString selectedInstanceId() const;
    QVariantMap selectedInstanceData() const;
    QVariantMap appSettings() const;
    Q_INVOKABLE void setGeneralPreferenceFromUi(const QString& key, bool value);
    Q_INVOKABLE void setDefaultCoreFromUi(const QString& core);
    Q_INVOKABLE bool setAppearancePreferenceFromUi(const QString& key, const QVariant& value);
    Q_INVOKABLE void openReleasesFromUi();
    Q_INVOKABLE void openDnsRoutingFromUi();
    Q_INVOKABLE QVariantMap instanceDnsRoutingData(const QString& instanceId) const;
    Q_INVOKABLE bool saveDnsRoutingFromUi(const QString& instanceId, const QString& dnsJson, const QString& routingJson);
    Q_INVOKABLE void editServerFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE void removeServerFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE int removeDuplicateServersFromUi(const QString& profileId);
    Q_INVOKABLE int removeTestedInvalidServersFromUi(const QString& profileId);
    Q_INVOKABLE void toggleServerPinnedFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE bool duplicateServerFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE bool toggleServerEnabledFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE bool moveServerFromUi(const QString& profileId, const QString& serverId, int direction);
    Q_INVOKABLE bool moveServerToProfileFromUi(const QString& profileId, const QString& serverId, const QString& targetProfileId);
    Q_INVOKABLE bool assignServerToInstanceFromUi(const QString& profileId, const QString& serverId, const QString& instanceId);
    Q_INVOKABLE void copyServerToClipboardFromUi(const QString& profileId, const QString& serverId);
    Q_INVOKABLE void testServerFromUi(const QString& profileId, const QString& serverId, const QString& mode = QStringLiteral("tcp"));
    Q_INVOKABLE void testInstanceFromUi(const QString& instanceId);
    Q_INVOKABLE void speedTestFromUi(const QString& instanceId);
    Q_INVOKABLE bool saveChainFromUi(const QString& name, const QVariantList& orderedHopIds, const QString& chainId);
    Q_INVOKABLE void exportProxyChainFromUi(const QString& profileId, const QString& chainId);
    Q_INVOKABLE void importProxyChainFromUi();
    Q_INVOKABLE bool importProxyChainFromFile(const QString& urlOrPath);
    Q_INVOKABLE bool exportProxyChainToFile(const QString& profileId, const QString& chainId, const QString& urlOrPath);
    Q_INVOKABLE bool exportProfileToFile(const QString& profileId, const QString& urlOrPath);
    Q_INVOKABLE bool importProfileFromFile(const QString& urlOrPath);
    Q_INVOKABLE QVariantMap serverEditorData(const QString& profileId, const QString& serverId) const;
    Q_INVOKABLE bool saveServerFromUi(const QString& name, const QString& protocol, const QString& address, int port, const QString& settingsJson, const QString& serverId);
    Q_INVOKABLE void refreshUiData();
    Q_INVOKABLE void resetTrafficCountersFromUi();
    Q_INVOKABLE void startInstanceFromUi(const QString& id);
    Q_INVOKABLE void stopInstanceFromUi(const QString& id);
    Q_INVOKABLE void restartInstanceFromUi(const QString& id);
    Q_INVOKABLE void startAllFromUi();
    Q_INVOKABLE void stopAllFromUi();
    Q_INVOKABLE void addInstanceFromUi();
    Q_INVOKABLE void addProfileFromUi();
    Q_INVOKABLE bool saveProfileFromUi(const QString& name, const QString& profileId);
    Q_INVOKABLE bool saveSubscriptionFromUi(const QString& subscriptionId, const QString& name, const QString& url, int intervalMinutes, bool enabled);
    Q_INVOKABLE bool removeSubscriptionFromUi(const QString& subscriptionId);
    Q_INVOKABLE void refreshProfileSubscriptionsFromUi();
    Q_INVOKABLE void backupDataFromUi();
    Q_INVOKABLE void backupDataToFile(const QString& path);
    Q_INVOKABLE void restoreDataFromUi();
    Q_INVOKABLE void restoreDataFromFile(const QString& path);
    Q_INVOKABLE void editInstanceFromUi(const QString& id);
    Q_INVOKABLE bool saveInstanceSettingsFromUi(const QString& id, const QString& name, const QString& profileId, const QString& serverId, const QString& core, int socksPort, int httpPort, bool autoStart, bool restartAfterSave = false);
    Q_INVOKABLE void selectProfileForInstanceFromUi(const QString& profileId);
    Q_INVOKABLE void duplicateInstanceFromUi(const QString& id);
    Q_INVOKABLE void removeInstanceFromUi(const QString& id);
    Q_INVOKABLE void toggleInstanceAutoStartFromUi(const QString& id);
    Q_INVOKABLE void viewInstanceLogsFromUi(const QString& id);
    Q_INVOKABLE QString instanceLogsFromUi(const QString& id) const;
    Q_INVOKABLE QString instanceAccessLogsFromUi(const QString& id) const;
    Q_INVOKABLE QString applicationLogsFromUi() const;
    Q_INVOKABLE bool saveTextFileFromUi(const QString& text, const QString& path) const;
    Q_INVOKABLE void editInstanceDnsFromUi(const QString& id);
    Q_INVOKABLE void renameProfileFromUi(const QString& id);
    Q_INVOKABLE void duplicateProfileFromUi(const QString& id);
    Q_INVOKABLE bool deleteProfileFromUi(const QString& id);
    Q_INVOKABLE void testProfileFromUi(const QString& id, const QString& mode = QStringLiteral("tcp"));
    Q_INVOKABLE void startWindowDrag();
    Q_INVOKABLE void startWindowResize(int edge);
    Q_INVOKABLE void minimizeWindow();
    Q_INVOKABLE void toggleMaximizeWindow();
    Q_INVOKABLE void closeWindow();
    Q_INVOKABLE void selectInstanceFromUi(const QString& id);
    Q_INVOKABLE void openPageFromUi(int index);
    Q_INVOKABLE void copySelectedServerFromUi();
    Q_INVOKABLE void pasteServersFromUi();
    Q_INVOKABLE void showAboutFromUi();
    Q_INVOKABLE void openProfileFromUi(const QString& id);
    Q_INVOKABLE void addServerFromUi(const QString& type);
    Q_INVOKABLE QString importServerLinksFromUi(const QString& text);
    QString configEditorJson() const;
    QString configEditorStatus() const;
    QString configEditorMode() const;
    QString coreManagerStatus() const { return coreManagerStatus_; }
    QString dnsRoutingStatus() const { return dnsRoutingStatus_; }
    QString proxyChainStatus() const { return proxyChainStatus_; }
    Q_INVOKABLE void openConfigEditorFromUi(const QString& instanceId, const QString& mode);
    Q_INVOKABLE void setConfigEditorTextFromUi(const QString& text);
    Q_INVOKABLE void formatConfigEditorFromUi();
    Q_INVOKABLE void saveConfigEditorFromUi(bool restart);
    Q_INVOKABLE void exportConfigEditorFromUi();
    Q_INVOKABLE void copyConfigEditorFromUi(const QString& text);
    Q_INVOKABLE void discardConfigOverrideFromUi();
signals:
    void uiDataChanged();
public:
    explicit MainWindow(QWidget* parent=nullptr);
    ~MainWindow() override;
    void setQmlWindow(QWindow* window);
protected:
    void resizeEvent(QResizeEvent* event) override;
private:
    void refreshInstances();void refreshInstanceDetails();void addDailyTraffic(quint64 upload,quint64 download);void refreshConfigEditor();void saveConfigEditor(bool restart);void exportConfigEditor();void restoreData(const QString& selectedPath = {});void editInstanceSettings(Instance instance,bool creating);void pollTrafficStats();void runNextTrafficStats();void startSingBoxTrafficStream(const Instance& instance);void stopSingBoxTrafficStream(const QUuid& id);void updateTrafficChart();void updateTrafficPresentation();void addInstance();void backupData(const QString& selectedPath = {});void duplicateSelectedInstance();void editSelectedInstance();void removeSelectedInstance();void toggleAutoStart();void editDnsRouting();void toggleSelectedServerEnabled();void moveSelectedServer(int direction);
    void scheduleServerUiRefresh();void invalidateSelectedProfileServersCache();
    void loadProfiles();void addProfile();void duplicateSelectedProfile();void editSelectedProfile();void deleteSelectedProfile();void addProfileTab(const Profile&);
    bool editServerDialog(Server& server,bool creating);void addServer();void addServer(const QString& protocol);void copySelectedServer();void pasteServers();void editSelectedServer();void importServerLinks();void removeSelectedServer();void refreshProfileServers(const QUuid&);
    void testServerLatency(const QUuid& profileId,const QUuid& serverId);void testAllServerLatencies(const QUuid& profileId);void runNextServerLatency();
    void addSubscription();void editSelectedSubscription();void removeSelectedSubscription();void refreshSubscriptions();void refreshDueSubscriptions();void fetchSubscription(const Subscription&);void refreshProfileSubscriptions(const QUuid&);
    void manageCores();void saveChainFromPage();void importProxyChain();void exportProxyChain(const QUuid& profileId,const QUuid& chainId);
    void testSelectedTunnel();void testAllServerTunnels(const QUuid& profileId,const QUuid& serverId = {},const QString& mode = QStringLiteral("real"));
    void runInstanceHttpTest(const QUuid& instanceId, bool measureSpeed);
    void startSelectedInstance();void stopSelectedInstance();void restartSelectedInstance();void startAllInstances();void stopAllInstances();void buildChain(const QUuid& existingChainId = {});void viewSelectedInstanceLogs();void editRawConfig();void testSelectedLatency();
    bool startInstance(const QUuid& id,bool useCurrentSelection);
    void launchValidatedInstance(const QUuid& id,const QString& executable,const QStringList& arguments,const QString& dataDirectory);
    void updateRuntimeState(const QUuid& id,InstanceState state);
    void scheduleCrashRecovery(const QUuid& id);
    [[nodiscard]] QUuid activeProfileId()const;
    QPointer<QWindow> qmlWindow_;
    QString coreManagerStatus_;
    QString dnsRoutingStatus_;
    QString proxyChainStatus_;
    QUuid qmlSelectedProfileId_;
    QUuid qmlSelectedInstanceId_;
    InstanceRegistry registry_;
    std::unique_ptr<DatabaseConnection> databaseConnection_;
    std::unique_ptr<InstanceRepository> repository_;
    std::unique_ptr<ProfileRepository> profileRepository_;
    CoreProcessManager processManager_;
    QHash<QUuid,QProcess*> validationProcesses_;
    QNetworkAccessManager* networkManager_{nullptr};QNetworkAccessManager* trafficNetworkManager_{nullptr};QString databasePath_;
    QGridLayout* dashboardInstancesGrid_{nullptr};QGridLayout* profilesCardsGrid_{nullptr};QScrollArea* dashboardInstancesScroll_{nullptr};QHash<QUuid,QString> egressInfo_;QSet<QUuid> egressRequests_;
    QTabWidget* workspaceTabs_{nullptr};QTableWidget* instanceTable_{nullptr};QListWidget* instanceListWidget_{nullptr};QLabel* instancesSummaryLabel_{nullptr};QLabel* runningSummaryLabel_{nullptr};QLabel* profilesSummaryLabel_{nullptr};QLabel* serversSummaryLabel_{nullptr};
    QComboBox* configEditorInstanceSelector_{nullptr};QComboBox* configEditorModeSelector_{nullptr};QPlainTextEdit* configEditorText_{nullptr};QLabel* configEditorStatus_{nullptr};
    QComboBox* activeInstanceSelector_{nullptr};QLabel* activeInstanceMeta_{nullptr};QLabel* activeInstanceStatus_{nullptr};QLabel* focusedInstanceHeader_{nullptr};
    QListWidget* chainNodesList_{nullptr};QTableWidget* profilesOverviewTable_{nullptr};QTableWidget* trafficTable_{nullptr};QPlainTextEdit* dashboardRecentEvents_{nullptr};QPlainTextEdit* logsViewer_{nullptr};QPlainTextEdit* accessLogsViewer_{nullptr};QPlainTextEdit* appLogsViewer_{nullptr};QTabWidget* logsTabs_{nullptr};QComboBox* logsInstanceSelector_{nullptr};QLabel* chainSummary_{nullptr};
    QHash<QString,QTableWidget*> profileTables_;QHash<QString,QListWidget*> profilePinnedLists_;QHash<QString,QTableWidget*> subscriptionTables_;QHash<QString,QLabel*> profileServerEmptyStates_;QHash<QString,QLabel*> profileSubscriptionEmptyStates_;QHash<QString,QLineEdit*> profileServerSearches_;QHash<QString,QLineEdit*> profileSubscriptionSearches_;QLineEdit* instanceSearch_{nullptr};QSet<QUuid> subscriptionsInFlight_;
    QQueue<Server> latencyQueue_;QSet<LatencyProbe*> latencyActiveProbes_;QHash<QUuid,qint64> tcpLatencyMs_;QHash<QUuid,qint64> realLatencyMs_;QHash<QUuid,double> downloadSpeedsMbps_;QHash<QUuid,QDateTime> serverLastTestedAt_;QQueue<QUuid> statsQueue_;QProcess* statsProcess_{nullptr};QHash<QUuid,QPair<quint64,quint64>> trafficCounters_;QHash<QUuid,QPair<quint64,quint64>> trafficCoreCounters_;QDate dailyTrafficDate_;QPair<quint64,quint64> dailyTrafficTotals_{0,0};QHash<QUuid,QPair<quint64,quint64>> trafficRates_;QHash<QUuid,qint64> trafficSampleTimes_;QHash<QUuid,QLabel*> instanceTrafficTotalsLabels_;QHash<QUuid,QLabel*> instanceTrafficRateLabels_;QHash<QUuid,QNetworkReply*> trafficReplies_;QHash<QUuid,QByteArray> trafficBuffers_;QHash<QUuid,int> trafficStreamFailures_;QHash<QUuid,QString> singBoxApiSecrets_;QHash<QUuid,QString> latencyResults_;QHash<QUuid,QString> serverCoreTestStatus_;QThread* serverTestThread_{nullptr};mutable QVariantList selectedProfileServersCache_;mutable QUuid selectedProfileServersCacheProfileId_;mutable bool selectedProfileServersCacheValid_{false};QHash<QUuid,QVariantMap> instanceTestResults_;QHash<QUuid,QDateTime> runtimeStartedAt_;QHash<QUuid,int> crashRestartAttempts_;QUuid latencyProfileId_;int latencyTotal_{0};int latencyCompleted_{0};bool latencyBatchActive_{false};bool serverCoreTestActive_{false};bool serverUiRefreshPending_{false};
};
} // namespace coredeck
