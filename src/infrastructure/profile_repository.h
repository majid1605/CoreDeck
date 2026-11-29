#pragma once
#include "domain/profile.h"
#include <QSqlDatabase>
#include <QString>

namespace coredeck {
class ProfileRepository final {
public:
    explicit ProfileRepository(const QString& databasePath);
    ~ProfileRepository();
    ProfileRepository(const ProfileRepository&) = delete;
    ProfileRepository& operator=(const ProfileRepository&) = delete;
    [[nodiscard]] bool isOpen() const noexcept;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] QList<Profile> profiles() const;
    [[nodiscard]] QList<Server> servers(const QUuid& profileId) const;
    bool saveProfile(const Profile& profile);
    bool removeProfile(const QUuid& profileId);
    bool saveServer(const Server& server);
    bool removeServer(const QUuid& serverId);
private:
    bool initializeSchema();
    QString connectionName_;
    QSqlDatabase database_;
    mutable QString lastError_;
};
} // namespace coredeck
