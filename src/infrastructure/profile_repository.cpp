#include "infrastructure/profile_repository.h"
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUrl>
namespace coredeck {
ProfileRepository::ProfileRepository(const QString& databasePath)
    : connectionName_(QUuid::createUuid().toString(QUuid::WithoutBraces)) {
    database_=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connectionName_);
    database_.setDatabaseName(databasePath);
    if (!database_.open()) { lastError_=database_.lastError().text(); return; }
    QSqlQuery pragma(database_);
    if (!pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) { lastError_=pragma.lastError().text(); return; }
    initializeSchema();
}
ProfileRepository::~ProfileRepository() {
    if (database_.isValid()) database_.close();
    database_=QSqlDatabase(); QSqlDatabase::removeDatabase(connectionName_);
}
bool ProfileRepository::isOpen() const noexcept { return database_.isOpen(); }
QString ProfileRepository::lastError() const { return lastError_; }
bool ProfileRepository::initializeSchema() {
    QSqlQuery query(database_);
    const QStringList statements{
        QStringLiteral("CREATE TABLE IF NOT EXISTS profiles (id TEXT PRIMARY KEY NOT NULL,name TEXT NOT NULL COLLATE NOCASE UNIQUE,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS servers (id TEXT PRIMARY KEY NOT NULL,profile_id TEXT NOT NULL,name TEXT NOT NULL,protocol TEXT NOT NULL,address TEXT NOT NULL,port INTEGER NOT NULL CHECK(port BETWEEN 1 AND 65535),settings_json TEXT NOT NULL DEFAULT '{}',enabled INTEGER NOT NULL DEFAULT 1,sort_order INTEGER NOT NULL DEFAULT 0,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,FOREIGN KEY(profile_id) REFERENCES profiles(id) ON DELETE CASCADE)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_servers_profile_name ON servers(profile_id,name COLLATE NOCASE)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_servers_profile_order ON servers(profile_id,sort_order)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS subscriptions (id TEXT PRIMARY KEY NOT NULL,profile_id TEXT NOT NULL,name TEXT NOT NULL,url TEXT NOT NULL,enabled INTEGER NOT NULL DEFAULT 1,update_interval_minutes INTEGER NOT NULL DEFAULT 360 CHECK(update_interval_minutes BETWEEN 5 AND 10080),last_updated_utc TEXT NOT NULL DEFAULT '',created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,FOREIGN KEY(profile_id) REFERENCES profiles(id) ON DELETE CASCADE)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_subscriptions_profile_url ON subscriptions(profile_id,url)")
    };
    for (const auto& statement:statements) if (!query.exec(statement)) { lastError_=query.lastError().text(); return false; }
    return true;
}
QList<Profile> ProfileRepository::profiles() const {
    QList<Profile> result; QSqlQuery query(database_);
    if (!query.exec(QStringLiteral("SELECT id,name FROM profiles ORDER BY name COLLATE NOCASE"))) { lastError_=query.lastError().text(); return result; }
    while(query.next()){Profile item;item.id=QUuid(query.value(0).toString());item.name=query.value(1).toString();result.append(item);}
    return result;
}
QList<Server> ProfileRepository::servers(const QUuid& profileId) const {
    QList<Server> result; QSqlQuery query(database_);
    query.prepare(QStringLiteral("SELECT id,profile_id,name,protocol,address,port,settings_json,enabled,sort_order FROM servers WHERE profile_id=:profile ORDER BY sort_order,name COLLATE NOCASE"));
    query.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();return result;}
    while(query.next()){Server item;item.id=QUuid(query.value(0).toString());item.profileId=QUuid(query.value(1).toString());item.name=query.value(2).toString();item.protocol=query.value(3).toString();item.address=query.value(4).toString();item.port=static_cast<quint16>(query.value(5).toUInt());item.settingsJson=query.value(6).toString();item.enabled=query.value(7).toBool();item.sortOrder=query.value(8).toInt();result.append(item);}
    return result;
}
QList<Subscription> ProfileRepository::subscriptions(const QUuid& profileId) const {
    QList<Subscription> result; QSqlQuery query(database_);
    query.prepare(QStringLiteral("SELECT id,profile_id,name,url,enabled,update_interval_minutes,last_updated_utc FROM subscriptions WHERE profile_id=:profile ORDER BY name COLLATE NOCASE"));
    query.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();return result;}
    while(query.next()){Subscription item;item.id=QUuid(query.value(0).toString());item.profileId=QUuid(query.value(1).toString());item.name=query.value(2).toString();item.url=query.value(3).toString();item.enabled=query.value(4).toBool();item.updateIntervalMinutes=query.value(5).toInt();item.lastUpdatedUtc=query.value(6).toString();result.append(item);}
    return result;
}
bool ProfileRepository::saveProfile(const Profile& profile) {
    if(!database_.isOpen()||profile.id.isNull()||profile.name.trimmed().isEmpty()){lastError_=QStringLiteral("Profile requires a valid ID and non-empty name.");return false;}
    QSqlQuery query(database_);query.prepare(QStringLiteral("INSERT INTO profiles(id,name) VALUES(:id,:name) ON CONFLICT(id) DO UPDATE SET name=excluded.name,updated_at=CURRENT_TIMESTAMP"));
    query.bindValue(QStringLiteral(":id"),profile.id.toString(QUuid::WithoutBraces));query.bindValue(QStringLiteral(":name"),profile.name.trimmed());
    if(!query.exec()){lastError_=query.lastError().text();return false;}return true;
}
bool ProfileRepository::removeProfile(const QUuid& id) {
    QSqlQuery query(database_);query.prepare(QStringLiteral("DELETE FROM profiles WHERE id=:id"));query.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();return false;}if(query.numRowsAffected()==0){lastError_=QStringLiteral("Profile was not found.");return false;}return true;
}
bool ProfileRepository::saveServer(const Server& server) {
    if(!database_.isOpen()||server.id.isNull()||server.profileId.isNull()||server.name.trimmed().isEmpty()||server.protocol.trimmed().isEmpty()||server.address.trimmed().isEmpty()||server.port==0){lastError_=QStringLiteral("Server requires a profile, name, protocol, address, and valid port.");return false;}
    QSqlQuery query(database_);query.prepare(QStringLiteral("INSERT INTO servers(id,profile_id,name,protocol,address,port,settings_json,enabled,sort_order) VALUES(:id,:profile,:name,:protocol,:address,:port,:settings,:enabled,:order) ON CONFLICT(id) DO UPDATE SET profile_id=excluded.profile_id,name=excluded.name,protocol=excluded.protocol,address=excluded.address,port=excluded.port,settings_json=excluded.settings_json,enabled=excluded.enabled,sort_order=excluded.sort_order,updated_at=CURRENT_TIMESTAMP"));
    query.bindValue(QStringLiteral(":id"),server.id.toString(QUuid::WithoutBraces));query.bindValue(QStringLiteral(":profile"),server.profileId.toString(QUuid::WithoutBraces));query.bindValue(QStringLiteral(":name"),server.name.trimmed());query.bindValue(QStringLiteral(":protocol"),server.protocol.trimmed().toLower());query.bindValue(QStringLiteral(":address"),server.address.trimmed());query.bindValue(QStringLiteral(":port"),server.port);query.bindValue(QStringLiteral(":settings"),server.settingsJson.isEmpty()?QStringLiteral("{}"):server.settingsJson);query.bindValue(QStringLiteral(":enabled"),server.enabled?1:0);query.bindValue(QStringLiteral(":order"),server.sortOrder);
    if(!query.exec()){lastError_=query.lastError().text();return false;}return true;
}
bool ProfileRepository::removeServer(const QUuid& id) {
    QSqlQuery query(database_);query.prepare(QStringLiteral("DELETE FROM servers WHERE id=:id"));query.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();return false;}if(query.numRowsAffected()==0){lastError_=QStringLiteral("Server was not found.");return false;}return true;
}
bool ProfileRepository::saveSubscription(const Subscription& item) {
    const QUrl url(item.url);
    if(!database_.isOpen()||item.id.isNull()||item.profileId.isNull()||item.name.trimmed().isEmpty()||!url.isValid()||url.host().isEmpty()||(url.scheme()!=QStringLiteral("http")&&url.scheme()!=QStringLiteral("https"))||item.updateIntervalMinutes<5||item.updateIntervalMinutes>10080){lastError_=QStringLiteral("Subscription requires a name, HTTP(S) URL, Profile, and interval from 5 to 10080 minutes.");return false;}
    QSqlQuery query(database_);query.prepare(QStringLiteral("INSERT INTO subscriptions(id,profile_id,name,url,enabled,update_interval_minutes,last_updated_utc) VALUES(:id,:profile,:name,:url,:enabled,:interval,:updated) ON CONFLICT(id) DO UPDATE SET profile_id=excluded.profile_id,name=excluded.name,url=excluded.url,enabled=excluded.enabled,update_interval_minutes=excluded.update_interval_minutes,updated_at=CURRENT_TIMESTAMP"));
    query.bindValue(QStringLiteral(":id"),item.id.toString(QUuid::WithoutBraces));query.bindValue(QStringLiteral(":profile"),item.profileId.toString(QUuid::WithoutBraces));query.bindValue(QStringLiteral(":name"),item.name.trimmed());query.bindValue(QStringLiteral(":url"),item.url.trimmed());query.bindValue(QStringLiteral(":enabled"),item.enabled?1:0);query.bindValue(QStringLiteral(":interval"),item.updateIntervalMinutes);query.bindValue(QStringLiteral(":updated"),item.lastUpdatedUtc);
    if(!query.exec()){lastError_=query.lastError().text();return false;}return true;
}
bool ProfileRepository::removeSubscription(const QUuid& id) {
    QSqlQuery query(database_);query.prepare(QStringLiteral("DELETE FROM subscriptions WHERE id=:id"));query.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();return false;}if(query.numRowsAffected()==0){lastError_=QStringLiteral("Subscription was not found.");return false;}return true;
}
bool ProfileRepository::markSubscriptionUpdated(const QUuid& id,const QString& timestamp) {
    QSqlQuery query(database_);query.prepare(QStringLiteral("UPDATE subscriptions SET last_updated_utc=:time,updated_at=CURRENT_TIMESTAMP WHERE id=:id"));
    query.bindValue(QStringLiteral(":time"),timestamp);query.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();return false;}if(query.numRowsAffected()==0){lastError_=QStringLiteral("Subscription was not found.");return false;}return true;
}
} // namespace coredeck
