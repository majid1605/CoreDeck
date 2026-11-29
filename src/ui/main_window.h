#pragma once
#include "application/instance_registry.h"
#include "infrastructure/instance_repository.h"
#include "infrastructure/profile_repository.h"
#include <QHash>
#include <QMainWindow>
#include <memory>
class QNetworkAccessManager;
class QTabWidget;
class QTableWidget;
namespace coredeck {
class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);
private:
    void refreshInstances();
    void addInstance();
    void removeSelectedInstance();
    void loadProfiles();
    void addProfile();
    void addProfileTab(const Profile& profile);
    void addServer();
    void importServerLinks();
    void removeSelectedServer();
    void refreshProfileServers(const QUuid& profileId);
    void addSubscription();
    void removeSelectedSubscription();
    void refreshSubscriptions();
    void refreshProfileSubscriptions(const QUuid& profileId);
    [[nodiscard]] QUuid activeProfileId() const;
    InstanceRegistry registry_;
    std::unique_ptr<InstanceRepository> repository_;
    std::unique_ptr<ProfileRepository> profileRepository_;
    QNetworkAccessManager* networkManager_{nullptr};
    QTabWidget* workspaceTabs_{nullptr};
    QTableWidget* instanceTable_{nullptr};
    QHash<QString,QTableWidget*> profileTables_;
    QHash<QString,QTableWidget*> subscriptionTables_;
};
} // namespace coredeck
