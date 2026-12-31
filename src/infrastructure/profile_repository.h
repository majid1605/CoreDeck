#pragma once
#include "domain/profile.h"
#include <QJsonDocument>
#include <QList>
#include <QHash>
#include <QVariantMap>
#include <QSqlDatabase>
#include <QByteArray>
#include <functional>
#include <memory>
#include <QString>
namespace coredeck {
class SecretBox;
class ProfileRepository final {
public:
    explicit ProfileRepository(const QString& databasePath);
    explicit ProfileRepository(const QSqlDatabase& sharedDatabase);
    ~ProfileRepository();
    ProfileRepository(const ProfileRepository&) = delete;
    ProfileRepository& operator=(const ProfileRepository&) = delete;
    [[nodiscard]] bool isOpen() const noexcept;
    [[nodiscard]] QString lastError() const;
    // Test-only injection; production application code must never set this provider.
    void setCredentialKeyProviderForTesting(std::function<QByteArray(QString*)> provider);
    [[nodiscard]] int schemaVersion() const;
    [[nodiscard]] QList<Profile> profiles() const;
    [[nodiscard]] QList<Server> servers(const QUuid& profileId) const;
    [[nodiscard]] QList<Server> allServers() const;
    [[nodiscard]] QList<Subscription> subscriptions(const QUuid& profileId) const;
    [[nodiscard]] QHash<QString, QVariantMap> profileStatistics() const;
    [[nodiscard]] QHash<QString, int> subscriptionServerCounts(const QUuid& profileId) const;
    bool saveProfile(const Profile& profile);
    bool saveProfileAndSubscriptionAtomically(const Profile& profile, const Subscription& subscription);
    bool duplicateProfile(const QUuid& sourceId,const QString& newName,Profile* duplicatedProfile = nullptr);
    bool removeProfile(const QUuid& profileId);
    bool saveServer(const Server& server);
    bool saveServersAtomically(const QList<Server>& servers);
    bool saveProfileAndServersAtomically(const Profile& profile, const QList<Server>& servers);
    bool saveServerTestResult(const QUuid& serverId, const QString& mode, bool success, const QString& result, double metric);
    [[nodiscard]] QList<ServerTestHistory> serverTestHistory(const QUuid& serverId, int limit = 100) const;
    bool removeServer(const QUuid& serverId);
    bool removeServers(const QList<QUuid>& serverIds);
    bool setServerPinned(const QUuid& serverId, bool pinned);
    bool reorderPinnedServers(const QUuid& profileId, const QList<QUuid>& orderedServerIds);
    bool setFavorite(const QUuid& serverId, bool favorite);
    bool replaceSubscriptionServers(const QUuid& subscriptionId, const QUuid& profileId, const QList<Server>& servers);
    bool saveSubscription(const Subscription& subscription);
    bool removeSubscription(const QUuid& subscriptionId);
    bool markSubscriptionUpdated(const QUuid& subscriptionId, const QString& utcTimestamp);
    [[nodiscard]] QJsonDocument exportChain(const QUuid& profileId,const QUuid& chainId) const;
    bool importChain(const QUuid& profileId,const QJsonDocument& archive,QUuid* importedChainId = nullptr);
    [[nodiscard]] QJsonDocument exportProfile(const QUuid& profileId) const;
    bool importProfile(const QJsonDocument& archive,Profile* importedProfile = nullptr);
private:
    bool initializeSchema();
    [[nodiscard]] const SecretBox* credentialBox(QString* error, bool createIfMissing) const;
    [[nodiscard]] QString openSettings(const QString& stored, const QString& serverName, bool* ok) const;
    [[nodiscard]] QString sealSettings(const QString& plaintext, const QString& serverName, bool* ok) const;
    QString connectionName_;
    QSqlDatabase database_;
    bool ownsConnection_{true};
    mutable QString lastError_;
    std::function<QByteArray(QString*)> credentialKeyProviderForTesting_;
    mutable std::unique_ptr<SecretBox> credentialBox_;
    mutable QString credentialBoxError_;
    mutable bool credentialBoxResolved_{false};
};
} // namespace coredeck
