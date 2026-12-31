#include "infrastructure/profile_repository.h"
#include "domain/dns_policy.h"
#include "core/chain_server_resolver.h"
#include "infrastructure/credential_key.h"
#include "infrastructure/secret_box.h"
#include <algorithm>
#include <QSqlError>
#include <QFile>
#include <QFileInfo>
#include <QSqlQuery>
#include <QStringList>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QUrl>
#include <openssl/crypto.h>
#include <utility>
namespace coredeck {
namespace {
bool restrictSqlitePermissions(const QString& databasePath, QString* error)
{
    for (const QString& path : {databasePath, databasePath + QStringLiteral("-wal"),
                                databasePath + QStringLiteral("-shm")}) {
        if (QFileInfo::exists(path) &&
            !QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
            if (error) *error = QStringLiteral("Cannot restrict SQLite database permissions: %1").arg(path);
            return false;
        }
    }
    return true;
}
}

ProfileRepository::ProfileRepository(const QString& databasePath)
    : connectionName_(QUuid::createUuid().toString(QUuid::WithoutBraces)) {
    database_=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connectionName_);
    database_.setDatabaseName(databasePath);
    if(!database_.open()){lastError_=database_.lastError().text();return;}
    QSqlQuery pragma(database_);if(!pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"))){lastError_=pragma.lastError().text();return;}
    if (!initializeSchema()) return;
    if (!restrictSqlitePermissions(databasePath, &lastError_)) {
        database_.close();
        return;
    }
}
ProfileRepository::ProfileRepository(const QSqlDatabase& sharedDatabase):database_(sharedDatabase),ownsConnection_(false){
    if(!database_.isOpen()){lastError_=QStringLiteral("Shared database connection is not open.");return;}
    if (!initializeSchema() || !restrictSqlitePermissions(database_.databaseName(), &lastError_)) return;
}
ProfileRepository::~ProfileRepository(){if(ownsConnection_){if(database_.isValid())database_.close();database_=QSqlDatabase();QSqlDatabase::removeDatabase(connectionName_);}}
bool ProfileRepository::isOpen()const noexcept{return database_.isOpen();}
QString ProfileRepository::lastError()const{return lastError_;}
void ProfileRepository::setCredentialKeyProviderForTesting(std::function<QByteArray(QString*)> provider)
{
    // Deliberately test-only: no application-facing controller or production
    // call site installs this provider. It is never backed by a file or env var.
    credentialKeyProviderForTesting_ = std::move(provider);
    credentialBox_.reset();
    credentialBoxError_.clear();
    credentialBoxResolved_ = false;
}

const SecretBox* ProfileRepository::credentialBox(QString* error, bool createIfMissing) const
{
    if (!credentialBoxResolved_) {
        credentialBoxResolved_ = true;
        QString keyError;
        QByteArray key;
        if (credentialKeyProviderForTesting_) {
            key = credentialKeyProviderForTesting_(&keyError);
        } else {
            // Reads are strictly read-only; only a write may create the first key.
            key = createIfMissing ? ensureCredentialKey(&keyError) : loadCredentialKey(&keyError);
        }
        if (key.size() == 32) {
            credentialBox_ = std::make_unique<SecretBox>(key);
            OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
            if (!credentialBox_->valid()) {
                credentialBox_.reset();
                credentialBoxError_ = QStringLiteral("The OS credential store returned an invalid encryption key.");
            }
        } else {
            if (!key.isEmpty())
                OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
            credentialBoxError_ = keyError.isEmpty()
                ? QStringLiteral("The OS credential key is unavailable.") : keyError;
        }
    }
    if (!credentialBox_) {
        if (error) *error = credentialBoxError_;
        return nullptr;
    }
    if (error) error->clear();
    return credentialBox_.get();
}

QString ProfileRepository::openSettings(const QString& stored, const QString& serverName, bool* ok) const
{
    if (ok) *ok = true;
    if (!SecretBox::looksEncrypted(stored))
        return stored;
    QString keyError;
    const SecretBox* box = credentialBox(&keyError, false);
    QString openError;
    const QString opened = box ? box->open(stored, &openError) : QString();
    if (!box || !openError.isEmpty()) {
        if (ok) *ok = false;
        lastError_ = QStringLiteral("Could not decrypt the credentials of server '%1'; the encryption key is missing or was rotated. Restore it from the OS secret store. Cause: %2")
            .arg(serverName, box ? openError : keyError);
        return {};
    }
    return opened;
}

QString ProfileRepository::sealSettings(const QString& plaintext, const QString& serverName, bool* ok) const
{
    if (ok) *ok = false;
    QString value = plaintext.isEmpty() ? QStringLiteral("{}") : plaintext;
    if (SecretBox::looksEncrypted(value)) {
        bool openedOk = false;
        value = openSettings(value, serverName, &openedOk);
        if (!openedOk) return {};
    }
    QString keyError;
    const SecretBox* box = credentialBox(&keyError, true);
    if (!box) {
        lastError_ = QStringLiteral("Could not encrypt the credentials of server '%1': %2").arg(serverName, keyError);
        return {};
    }
    QString sealError;
    const QString sealed = box->seal(value, &sealError);
    if (!sealError.isEmpty() || sealed.isEmpty()) {
        lastError_ = QStringLiteral("Could not encrypt the credentials of server '%1': %2").arg(serverName, sealError);
        return {};
    }
    if (ok) *ok = true;
    return sealed;
}
int ProfileRepository::schemaVersion()const{QSqlQuery q(database_);if(!q.exec(QStringLiteral("SELECT COALESCE(MAX(version),0) FROM profile_schema_migrations"))||!q.next())return 0;return q.value(0).toInt();}
bool ProfileRepository::initializeSchema(){
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    struct TransactionRollback {QSqlDatabase& database;bool committed{false};~TransactionRollback(){if(!committed)database.rollback();}};
    TransactionRollback transaction{database_};
    QSqlQuery query(database_);
    const QStringList statements{
        QStringLiteral("CREATE TABLE IF NOT EXISTS profile_schema_migrations (version INTEGER PRIMARY KEY NOT NULL,name TEXT NOT NULL,applied_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS profiles (id TEXT PRIMARY KEY NOT NULL,name TEXT NOT NULL COLLATE NOCASE UNIQUE,dns_json TEXT NOT NULL DEFAULT '{\"servers\":[\"1.1.1.1\",\"8.8.8.8\"]}',routing_rules_json TEXT NOT NULL DEFAULT '[]',created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS servers (id TEXT PRIMARY KEY NOT NULL,profile_id TEXT NOT NULL,subscription_id TEXT NULL,name TEXT NOT NULL,protocol TEXT NOT NULL,address TEXT NOT NULL,port INTEGER NOT NULL CHECK(port BETWEEN 1 AND 65535),settings_json TEXT NOT NULL DEFAULT '{}',enabled INTEGER NOT NULL DEFAULT 1,sort_order INTEGER NOT NULL DEFAULT 0,is_pinned INTEGER NOT NULL DEFAULT 0,pinned_order INTEGER NOT NULL DEFAULT 0,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,FOREIGN KEY(profile_id) REFERENCES profiles(id) ON DELETE CASCADE)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_servers_profile_order ON servers(profile_id,sort_order)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS server_test_results (server_id TEXT NOT NULL,mode TEXT NOT NULL,status TEXT NOT NULL,result TEXT NOT NULL,metric REAL NOT NULL DEFAULT -1,tested_at_utc TEXT NOT NULL,PRIMARY KEY(server_id,mode),FOREIGN KEY(server_id) REFERENCES servers(id) ON DELETE CASCADE)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_server_test_results_recent ON server_test_results(server_id,tested_at_utc DESC)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS server_test_history (id INTEGER PRIMARY KEY AUTOINCREMENT,server_id TEXT NOT NULL,mode TEXT NOT NULL,status TEXT NOT NULL,result TEXT NOT NULL,metric REAL NOT NULL DEFAULT -1,tested_at_utc TEXT NOT NULL,FOREIGN KEY(server_id) REFERENCES servers(id) ON DELETE CASCADE)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_server_test_history_recent ON server_test_history(server_id,tested_at_utc DESC,id DESC)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS subscriptions (id TEXT PRIMARY KEY NOT NULL,profile_id TEXT NOT NULL,name TEXT NOT NULL,url TEXT NOT NULL,enabled INTEGER NOT NULL DEFAULT 1,update_interval_minutes INTEGER NOT NULL DEFAULT 360 CHECK(update_interval_minutes BETWEEN 5 AND 10080),last_updated_utc TEXT NOT NULL DEFAULT '',created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,FOREIGN KEY(profile_id) REFERENCES profiles(id) ON DELETE CASCADE)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_subscriptions_profile_url ON subscriptions(profile_id,url)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_subscriptions_profile_name ON subscriptions(profile_id,name COLLATE NOCASE)")
    };
    for(const auto& statement:statements)if(!query.exec(statement)){lastError_=query.lastError().text();return false;}
    bool hasSubscriptionColumn=false;
    if(!query.exec(QStringLiteral("PRAGMA table_info(servers)"))){lastError_=query.lastError().text();return false;}
    while(query.next())if(query.value(1).toString()==QStringLiteral("subscription_id"))hasSubscriptionColumn=true;
    if(!hasSubscriptionColumn&&!query.exec(QStringLiteral("ALTER TABLE servers ADD COLUMN subscription_id TEXT NULL"))){lastError_=query.lastError().text();return false;}
    if(!query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_servers_subscription ON servers(subscription_id)"))){lastError_=query.lastError().text();return false;}
    QSet<QString> serverColumns;
    if(!query.exec(QStringLiteral("PRAGMA table_info(servers)"))){lastError_=query.lastError().text();return false;}
    while(query.next())serverColumns.insert(query.value(1).toString());
    if(!serverColumns.contains(QStringLiteral("is_pinned"))&&!query.exec(QStringLiteral("ALTER TABLE servers ADD COLUMN is_pinned INTEGER NOT NULL DEFAULT 0"))){lastError_=query.lastError().text();return false;}
    if(!serverColumns.contains(QStringLiteral("pinned_order"))&&!query.exec(QStringLiteral("ALTER TABLE servers ADD COLUMN pinned_order INTEGER NOT NULL DEFAULT 0"))){lastError_=query.lastError().text();return false;}
    if(!query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_servers_profile_pinned_order ON servers(profile_id,is_pinned DESC,pinned_order,sort_order)"))){lastError_=query.lastError().text();return false;}

    // Migration 5: Add DNS and Routing JSON columns to profiles table
    QSet<QString> profileColumns;
    if(!query.exec(QStringLiteral("PRAGMA table_info(profiles)"))){lastError_=query.lastError().text();return false;}
    while(query.next())profileColumns.insert(query.value(1).toString());
    if(!profileColumns.contains(QStringLiteral("dns_json"))&&!query.exec(QStringLiteral("ALTER TABLE profiles ADD COLUMN dns_json TEXT NOT NULL DEFAULT '{\"servers\":[\"1.1.1.1\",\"8.8.8.8\"]}'"))){lastError_=query.lastError().text();return false;}
    if(!profileColumns.contains(QStringLiteral("routing_rules_json"))&&!query.exec(QStringLiteral("ALTER TABLE profiles ADD COLUMN routing_rules_json TEXT NOT NULL DEFAULT '[]'"))){lastError_=query.lastError().text();return false;}

    query.prepare(QStringLiteral("INSERT OR IGNORE INTO profile_schema_migrations(version,name) VALUES(1,:name)"));
    query.bindValue(QStringLiteral(":name"),QStringLiteral("instance_storage_and_runtime_settings"));
    if(!query.exec()){lastError_=query.lastError().text();return false;}
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO profile_schema_migrations(version,name) VALUES(2,:name)"));
    query.bindValue(QStringLiteral(":name"),QStringLiteral("profiles_servers_and_subscriptions"));
    if(!query.exec()){lastError_=query.lastError().text();return false;}
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO profile_schema_migrations(version,name) VALUES(3,:name)"));
    query.bindValue(QStringLiteral(":name"),QStringLiteral("pinned_servers_and_persistent_order"));
    if(!query.exec()){lastError_=query.lastError().text();return false;}
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO profile_schema_migrations(version,name) VALUES(4,:name)"));
    query.bindValue(QStringLiteral(":name"),QStringLiteral("persistent_server_test_results"));
    if(!query.exec()){lastError_=query.lastError().text();return false;}
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO profile_schema_migrations(version,name) VALUES(5,:name)"));
    query.bindValue(QStringLiteral(":name"),QStringLiteral("profile_dns_and_routing"));
    if(!query.exec()){lastError_=query.lastError().text();return false;}

    // Migration 6: Allow duplicate server names within a profile
    // Drop the unique index if it exists from a previous migration
    if(!query.exec(QStringLiteral("DROP INDEX IF EXISTS idx_servers_profile_name"))){lastError_=query.lastError().text();return false;}
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO profile_schema_migrations(version,name) VALUES(6,:name)"));
    query.bindValue(QStringLiteral(":name"),QStringLiteral("allow_duplicate_server_names"));
    if(!query.exec()){lastError_=query.lastError().text();return false;}

    query.prepare(QStringLiteral("INSERT OR IGNORE INTO profile_schema_migrations(version,name) VALUES(7,:name)"));
    query.bindValue(QStringLiteral(":name"),QStringLiteral("append_only_server_test_history"));
    if(!query.exec()){lastError_=query.lastError().text();return false;}
    query.finish();
    if(!database_.commit()){lastError_=database_.lastError().text();return false;}
    transaction.committed=true;
    return true;
}
QList<Profile> ProfileRepository::profiles()const{
    QList<Profile> result;QSqlQuery q(database_);if(!q.exec(QStringLiteral("SELECT id,name,dns_json,routing_rules_json FROM profiles ORDER BY name COLLATE NOCASE"))){lastError_=q.lastError().text();return result;}
    while(q.next()){Profile x;x.id=QUuid(q.value(0).toString());x.name=q.value(1).toString();x.dnsJson=q.value(2).toString();x.routingRulesJson=q.value(3).toString();result.append(x);}return result;
}
QList<Server> ProfileRepository::servers(const QUuid& profileId) const {
    QList<Server> result;
    QStringList decryptionErrors;
    lastError_.clear();
    if (!database_.isOpen() || profileId.isNull()) {
        lastError_ = QStringLiteral("An open database and valid Profile ID are required.");
        return result;
    }

    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "SELECT s.id,s.profile_id,s.subscription_id,s.name,s.protocol,s.address,s.port,"
        "s.settings_json,s.enabled,s.sort_order,s.is_pinned,s.pinned_order,"
        "COALESCE(t.tcp_result,'—'),COALESCE(t.tcp_metric,-1),"
        "COALESCE(t.real_result,'—'),COALESCE(t.real_metric,-1),"
        "COALESCE(t.speed_result,'—'),COALESCE(t.speed_metric,-1),"
        "COALESCE(t.last_tested_at,''),COALESCE(t.tcp_status,''),"
        "COALESCE(t.real_status,''),COALESCE(t.speed_status,''),"
        "COALESCE(t.tcp_tested_at,''),COALESCE(t.real_tested_at,''),COALESCE(t.speed_tested_at,'') "
        "FROM servers s "
        "LEFT JOIN ("
        " SELECT server_id,"
        " MAX(CASE WHEN mode='tcp' THEN result END) AS tcp_result,"
        " MAX(CASE WHEN mode='tcp' THEN metric END) AS tcp_metric,"
        " MAX(CASE WHEN mode='tcp' THEN status END) AS tcp_status,"
        " MAX(CASE WHEN mode='real' THEN result END) AS real_result,"
        " MAX(CASE WHEN mode='real' THEN metric END) AS real_metric,"
        " MAX(CASE WHEN mode='real' THEN status END) AS real_status,"
        " MAX(CASE WHEN mode='speed' THEN result END) AS speed_result,"
        " MAX(CASE WHEN mode='speed' THEN metric END) AS speed_metric,"
        " MAX(CASE WHEN mode='speed' THEN status END) AS speed_status,"
        " MAX(tested_at_utc) AS last_tested_at,"
        " MAX(CASE WHEN mode='tcp' THEN tested_at_utc END) AS tcp_tested_at,"
        " MAX(CASE WHEN mode='real' THEN tested_at_utc END) AS real_tested_at,"
        " MAX(CASE WHEN mode='speed' THEN tested_at_utc END) AS speed_tested_at"
        " FROM server_test_results GROUP BY server_id"
        ") t ON t.server_id=s.id "
        "WHERE s.profile_id=:profile "
        "ORDER BY s.is_pinned DESC,s.pinned_order,s.sort_order,s.name COLLATE NOCASE"));
    query.bindValue(QStringLiteral(":profile"), profileId.toString(QUuid::WithoutBraces));
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        return result;
    }

    while (query.next()) {
        Server server;
        server.id = QUuid(query.value(0).toString());
        server.profileId = QUuid(query.value(1).toString());
        server.subscriptionId = QUuid(query.value(2).toString());
        server.name = query.value(3).toString();
        server.protocol = query.value(4).toString();
        server.address = query.value(5).toString();
        server.port = static_cast<quint16>(query.value(6).toUInt());
        bool settingsOk = false;
        server.settingsJson = openSettings(query.value(7).toString(), server.name, &settingsOk);
        server.credentialsReadable = settingsOk;
        if (!settingsOk) decryptionErrors.append(lastError_);
        server.enabled = query.value(8).toBool();
        server.sortOrder = query.value(9).toInt();
        server.pinned = query.value(10).toBool();
        server.pinnedOrder = query.value(11).toInt();
        server.tcpTestResult = query.value(12).toString();
        server.tcpLatencyMs = query.value(13).toLongLong();
        server.realTestResult = query.value(14).toString();
        server.realLatencyMs = query.value(15).toLongLong();
        server.speedTestResult = query.value(16).toString();
        server.downloadSpeedMbps = query.value(17).toDouble();
        server.lastTestedAtUtc = query.value(18).toString();
        server.tcpTestStatus = query.value(19).toString();
        server.realTestStatus = query.value(20).toString();
        server.speedTestStatus = query.value(21).toString();
        server.tcpTestedAtUtc = query.value(22).toString();
        server.realTestedAtUtc = query.value(23).toString();
        server.speedTestedAtUtc = query.value(24).toString();
        result.append(server);
    }

    if (!decryptionErrors.isEmpty()) {
        lastError_ = decryptionErrors.join(QLatin1Char('\n'));
        return result;
    }
    lastError_.clear();
    return result;
}

// A favorite is moved out of its subscription, so a refresh never replaces or removes it.
bool ProfileRepository::setFavorite(const QUuid& serverId,bool favorite){
    if(serverId.isNull()){lastError_=QStringLiteral("Server ID is invalid.");return false;}
    QSqlQuery query(database_);
    query.prepare(favorite
        ? QStringLiteral("UPDATE servers SET is_pinned=1,pinned_order=(SELECT COALESCE(MAX(pinned_order),-1)+1 FROM servers WHERE is_pinned=1 AND profile_id=(SELECT profile_id FROM servers WHERE id=:id)),subscription_id=NULL,updated_at=CURRENT_TIMESTAMP WHERE id=:id")
        : QStringLiteral("UPDATE servers SET is_pinned=0,pinned_order=0,updated_at=CURRENT_TIMESTAMP WHERE id=:id"));
    query.bindValue(QStringLiteral(":id"),serverId.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();return false;}
    if(query.numRowsAffected()==0){lastError_=QStringLiteral("Server was not found.");return false;}
    lastError_.clear();
    return true;
}
bool ProfileRepository::saveServerTestResult(const QUuid& serverId,const QString& mode,bool success,const QString& result,double metric){
    const QString normalizedMode=mode.trimmed().toLower();
    if(serverId.isNull()||(normalizedMode!=QStringLiteral("tcp")&&normalizedMode!=QStringLiteral("real")&&normalizedMode!=QStringLiteral("speed"))){
        lastError_=QStringLiteral("Invalid server test result identity or mode.");return false;
    }
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    const QString timestamp=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    const QString status=success?QStringLiteral("success"):QStringLiteral("failed");
    QSqlQuery history(database_);
    history.prepare(QStringLiteral("INSERT INTO server_test_history(server_id,mode,status,result,metric,tested_at_utc) VALUES(:server,:mode,:status,:result,:metric,:tested)"));
    history.bindValue(QStringLiteral(":server"),serverId.toString(QUuid::WithoutBraces));
    history.bindValue(QStringLiteral(":mode"),normalizedMode);
    history.bindValue(QStringLiteral(":status"),status);
    history.bindValue(QStringLiteral(":result"),result);
    history.bindValue(QStringLiteral(":metric"),metric);
    history.bindValue(QStringLiteral(":tested"),timestamp);
    if(!history.exec()){lastError_=history.lastError().text();database_.rollback();return false;}
    QSqlQuery latest(database_);
    latest.prepare(QStringLiteral("INSERT INTO server_test_results(server_id,mode,status,result,metric,tested_at_utc) VALUES(:server,:mode,:status,:result,:metric,:tested) ON CONFLICT(server_id,mode) DO UPDATE SET status=excluded.status,result=excluded.result,metric=excluded.metric,tested_at_utc=excluded.tested_at_utc"));
    latest.bindValue(QStringLiteral(":server"),serverId.toString(QUuid::WithoutBraces));
    latest.bindValue(QStringLiteral(":mode"),normalizedMode);
    latest.bindValue(QStringLiteral(":status"),status);
    latest.bindValue(QStringLiteral(":result"),result);
    latest.bindValue(QStringLiteral(":metric"),metric);
    latest.bindValue(QStringLiteral(":tested"),timestamp);
    if(!latest.exec()){lastError_=latest.lastError().text();database_.rollback();return false;}
    QSqlQuery prune(database_);
    prune.prepare(QStringLiteral("DELETE FROM server_test_history WHERE server_id=:server AND id NOT IN (SELECT id FROM server_test_history WHERE server_id=:server ORDER BY id DESC LIMIT 500)"));
    prune.bindValue(QStringLiteral(":server"),serverId.toString(QUuid::WithoutBraces));
    if(!prune.exec()){lastError_=prune.lastError().text();database_.rollback();return false;}
    if(!database_.commit()){lastError_=database_.lastError().text();database_.rollback();return false;}
    lastError_.clear();return true;
}
QList<ServerTestHistory> ProfileRepository::serverTestHistory(const QUuid& serverId,int limit)const{
    QList<ServerTestHistory> result;
    if(serverId.isNull()||limit<1||limit>500){lastError_=QStringLiteral("Test history requires a valid Server ID and a limit between 1 and 500.");return result;}
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("SELECT id,server_id,mode,status,result,metric,tested_at_utc FROM server_test_history WHERE server_id=:server ORDER BY id DESC LIMIT :limit"));
    query.bindValue(QStringLiteral(":server"),serverId.toString(QUuid::WithoutBraces));
    query.bindValue(QStringLiteral(":limit"),limit);
    if(!query.exec()){lastError_=query.lastError().text();return result;}
    while(query.next()){
        ServerTestHistory item;
        item.id=query.value(0).toLongLong();
        item.serverId=QUuid(query.value(1).toString());
        item.mode=query.value(2).toString();
        item.status=query.value(3).toString();
        item.result=query.value(4).toString();
        item.metric=query.value(5).toDouble();
        item.testedAtUtc=query.value(6).toString();
        result.append(item);
    }
    lastError_.clear();return result;
}

QList<Server> ProfileRepository::allServers() const {
    QList<Server> result;
    QStringList decryptionErrors;
    lastError_.clear();
    if (!database_.isOpen()) { lastError_ = QStringLiteral("An open database is required."); return result; }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "SELECT s.id,s.profile_id,s.subscription_id,s.name,s.protocol,s.address,s.port,"
        "s.settings_json,s.enabled,s.sort_order,s.is_pinned,s.pinned_order,"
        "COALESCE(t.tcp_result,'—'),COALESCE(t.tcp_metric,-1),"
        "COALESCE(t.real_result,'—'),COALESCE(t.real_metric,-1),"
        "COALESCE(t.speed_result,'—'),COALESCE(t.speed_metric,-1),"
        "COALESCE(t.last_tested_at,''),COALESCE(t.tcp_status,''),"
        "COALESCE(t.real_status,''),COALESCE(t.speed_status,'') "
        "FROM servers s LEFT JOIN ("
        " SELECT server_id,"
        " MAX(CASE WHEN mode='tcp' THEN result END) AS tcp_result,"
        " MAX(CASE WHEN mode='tcp' THEN metric END) AS tcp_metric,"
        " MAX(CASE WHEN mode='tcp' THEN status END) AS tcp_status,"
        " MAX(CASE WHEN mode='real' THEN result END) AS real_result,"
        " MAX(CASE WHEN mode='real' THEN metric END) AS real_metric,"
        " MAX(CASE WHEN mode='real' THEN status END) AS real_status,"
        " MAX(CASE WHEN mode='speed' THEN result END) AS speed_result,"
        " MAX(CASE WHEN mode='speed' THEN metric END) AS speed_metric,"
        " MAX(CASE WHEN mode='speed' THEN status END) AS speed_status,"
        " MAX(tested_at_utc) AS last_tested_at"
        " FROM server_test_results GROUP BY server_id"
        ") t ON t.server_id=s.id "
        "ORDER BY s.profile_id,s.is_pinned DESC,s.pinned_order,s.sort_order,s.name COLLATE NOCASE"));
    if (!query.exec()) { lastError_ = query.lastError().text(); return result; }
    while (query.next()) {
        Server server;
        server.id=QUuid(query.value(0).toString()); server.profileId=QUuid(query.value(1).toString());
        server.subscriptionId=QUuid(query.value(2).toString()); server.name=query.value(3).toString();
        server.protocol=query.value(4).toString(); server.address=query.value(5).toString();
        server.port=static_cast<quint16>(query.value(6).toUInt());
        bool settingsOk = false;
        server.settingsJson=openSettings(query.value(7).toString(), server.name, &settingsOk);
        server.credentialsReadable = settingsOk;
        if (!settingsOk) decryptionErrors.append(lastError_);
        server.enabled=query.value(8).toBool(); server.sortOrder=query.value(9).toInt();
        server.pinned=query.value(10).toBool(); server.pinnedOrder=query.value(11).toInt();
        server.tcpTestResult=query.value(12).toString(); server.tcpLatencyMs=query.value(13).toLongLong();
        server.realTestResult=query.value(14).toString(); server.realLatencyMs=query.value(15).toLongLong();
        server.speedTestResult=query.value(16).toString(); server.downloadSpeedMbps=query.value(17).toDouble();
        server.lastTestedAtUtc=query.value(18).toString(); server.tcpTestStatus=query.value(19).toString();
        server.realTestStatus=query.value(20).toString(); server.speedTestStatus=query.value(21).toString();
        result.append(server);
    }
    if (!decryptionErrors.isEmpty()) {
        lastError_ = decryptionErrors.join(QLatin1Char('\n'));
        return result;
    }
    lastError_.clear();
    return result;
}

QList<Subscription> ProfileRepository::subscriptions(const QUuid& profileId)const{
    QList<Subscription> result;QSqlQuery q(database_);q.prepare(QStringLiteral("SELECT id,profile_id,name,url,enabled,update_interval_minutes,last_updated_utc FROM subscriptions WHERE profile_id=:profile ORDER BY name COLLATE NOCASE"));
    q.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));if(!q.exec()){lastError_=q.lastError().text();return result;}
    while(q.next()){Subscription x;x.id=QUuid(q.value(0).toString());x.profileId=QUuid(q.value(1).toString());x.name=q.value(2).toString();x.url=q.value(3).toString();x.enabled=q.value(4).toBool();x.updateIntervalMinutes=q.value(5).toInt();x.lastUpdatedUtc=q.value(6).toString();result.append(x);}return result;
}
QHash<QString, QVariantMap> ProfileRepository::profileStatistics() const {
    QHash<QString, QVariantMap> result;
    if (!database_.isOpen())
        return result;

    QSqlQuery query(database_);
    const QString sql = QStringLiteral(
        "SELECT p.id,"
        "(SELECT COUNT(*) FROM servers s WHERE s.profile_id=p.id),"
        "(SELECT COUNT(*) FROM subscriptions sub WHERE sub.profile_id=p.id),"
        "(SELECT COUNT(*) FROM servers s WHERE s.profile_id=p.id AND s.subscription_id IS NULL),"
        "(SELECT COUNT(*) FROM servers s WHERE s.profile_id=p.id AND s.subscription_id IS NOT NULL),"
        "(SELECT id FROM subscriptions sub WHERE sub.profile_id=p.id ORDER BY name COLLATE NOCASE LIMIT 1),"
        "(SELECT name FROM subscriptions sub WHERE sub.profile_id=p.id ORDER BY name COLLATE NOCASE LIMIT 1),"
        "(SELECT url FROM subscriptions sub WHERE sub.profile_id=p.id ORDER BY name COLLATE NOCASE LIMIT 1),"
        "(SELECT update_interval_minutes FROM subscriptions sub WHERE sub.profile_id=p.id ORDER BY name COLLATE NOCASE LIMIT 1),"
        "(SELECT last_updated_utc FROM subscriptions sub WHERE sub.profile_id=p.id ORDER BY name COLLATE NOCASE LIMIT 1) "
        "FROM profiles p");
    if (!query.exec(sql)) {
        lastError_ = query.lastError().text();
        return result;
    }

    while (query.next()) {
        QVariantMap counts;
        counts.insert(QStringLiteral("serverCount"), query.value(1).toInt());
        counts.insert(QStringLiteral("subscriptionCount"), query.value(2).toInt());
        counts.insert(QStringLiteral("manualServersCount"), query.value(3).toInt());
        counts.insert(QStringLiteral("subscriptionServersCount"), query.value(4).toInt());
        counts.insert(QStringLiteral("firstSubscriptionId"), query.value(5).toString());
        counts.insert(QStringLiteral("firstSubscriptionName"), query.value(6).toString());
        counts.insert(QStringLiteral("firstSubscriptionUrl"), query.value(7).toString());
        counts.insert(QStringLiteral("firstSubscriptionInterval"), query.value(8).toInt());
        counts.insert(QStringLiteral("firstSubscriptionLastRefresh"), query.value(9).toString());
        result.insert(query.value(0).toString(), counts);
    }
    lastError_.clear();
    return result;
}

QHash<QString, int> ProfileRepository::subscriptionServerCounts(const QUuid& profileId) const {
    QHash<QString, int> result;
    if (!database_.isOpen() || profileId.isNull()) {
        lastError_ = QStringLiteral("An open database and valid Profile ID are required.");
        return result;
    }

    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "SELECT subscription_id,COUNT(*) FROM servers "
        "WHERE profile_id=:profile AND subscription_id IS NOT NULL "
        "GROUP BY subscription_id"));
    query.bindValue(QStringLiteral(":profile"), profileId.toString(QUuid::WithoutBraces));
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        return result;
    }
    while (query.next())
        result.insert(query.value(0).toString(), query.value(1).toInt());
    lastError_.clear();
    return result;
}

bool ProfileRepository::saveProfile(const Profile& x){
    if(!database_.isOpen()||x.id.isNull()||x.name.trimmed().isEmpty()){lastError_=QStringLiteral("Profile requires a valid ID and non-empty name.");return false;}
    const DnsPolicyResult dnsPolicy = DnsPolicy::build(x.dnsJson);
    if (!dnsPolicy.ok) {
        lastError_ = QStringLiteral("Invalid Profile DNS policy: %1").arg(dnsPolicy.error);
        return false;
    }
    QSqlQuery q(database_);q.prepare(QStringLiteral("INSERT INTO profiles(id,name,dns_json,routing_rules_json) VALUES(:id,:name,:dns,:routing) ON CONFLICT(id) DO UPDATE SET name=excluded.name,dns_json=excluded.dns_json,routing_rules_json=excluded.routing_rules_json,updated_at=CURRENT_TIMESTAMP"));
    q.bindValue(QStringLiteral(":id"),x.id.toString(QUuid::WithoutBraces));
    q.bindValue(QStringLiteral(":name"),x.name.trimmed());
    q.bindValue(QStringLiteral(":dns"),x.dnsJson.isEmpty()?QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})"):x.dnsJson);
    q.bindValue(QStringLiteral(":routing"),x.routingRulesJson.isEmpty()?QStringLiteral("[]"):x.routingRulesJson);
    if(!q.exec()){lastError_=q.lastError().text();return false;}return true;
}
bool ProfileRepository::duplicateProfile(const QUuid& sourceId,const QString& newName,Profile* duplicatedProfile){
    const QString normalizedName=newName.trimmed();
    if(!database_.isOpen()||sourceId.isNull()||normalizedName.isEmpty()){
        lastError_=QStringLiteral("Duplicating a Profile requires a valid source and non-empty name.");return false;
    }
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    struct TransactionRollback {QSqlDatabase& database;bool committed{false};~TransactionRollback(){if(!committed)database.rollback();}};
    TransactionRollback transaction{database_};

    QSqlQuery sourceProfile(database_);
    sourceProfile.prepare(QStringLiteral("SELECT id FROM profiles WHERE id=:id"));
    sourceProfile.bindValue(QStringLiteral(":id"),sourceId.toString(QUuid::WithoutBraces));
    if(!sourceProfile.exec()){lastError_=sourceProfile.lastError().text();return false;}
    if(!sourceProfile.next()){lastError_=QStringLiteral("Source Profile was not found.");return false;}
    sourceProfile.finish();

    Profile copy;copy.name=normalizedName;
    QSqlQuery insertProfile(database_);
    insertProfile.prepare(QStringLiteral("INSERT INTO profiles(id,name) VALUES(:id,:name)"));
    insertProfile.bindValue(QStringLiteral(":id"),copy.id.toString(QUuid::WithoutBraces));
    insertProfile.bindValue(QStringLiteral(":name"),copy.name);
    if(!insertProfile.exec()){lastError_=insertProfile.lastError().text();return false;}
    insertProfile.finish();

    lastError_.clear();
    const auto sourceSubscriptions=subscriptions(sourceId);
    if(!lastError_.isEmpty())return false;
    QHash<QUuid,QUuid> subscriptionIds;
    QSqlQuery insertSubscription(database_);
    insertSubscription.prepare(QStringLiteral("INSERT INTO subscriptions(id,profile_id,name,url,enabled,update_interval_minutes,last_updated_utc) VALUES(:id,:profile,:name,:url,:enabled,:interval,:updated)"));
    for(const auto& original:sourceSubscriptions){
        const QUuid newId=QUuid::createUuid();subscriptionIds.insert(original.id,newId);
        insertSubscription.bindValue(QStringLiteral(":id"),newId.toString(QUuid::WithoutBraces));
        insertSubscription.bindValue(QStringLiteral(":profile"),copy.id.toString(QUuid::WithoutBraces));
        insertSubscription.bindValue(QStringLiteral(":name"),original.name);
        insertSubscription.bindValue(QStringLiteral(":url"),original.url);
        insertSubscription.bindValue(QStringLiteral(":enabled"),original.enabled?1:0);
        insertSubscription.bindValue(QStringLiteral(":interval"),original.updateIntervalMinutes);
        insertSubscription.bindValue(QStringLiteral(":updated"),original.lastUpdatedUtc);
        if(!insertSubscription.exec()){lastError_=insertSubscription.lastError().text();return false;}
        insertSubscription.finish();
    }

    lastError_.clear();
    const auto sourceServers=servers(sourceId);
    if(!lastError_.isEmpty())return false;
    QHash<QUuid,QUuid> serverIds;
    for(const auto& original:sourceServers)serverIds.insert(original.id,QUuid::createUuid());

    QSqlQuery insertServer(database_);
    insertServer.prepare(QStringLiteral("INSERT INTO servers(id,profile_id,subscription_id,name,protocol,address,port,settings_json,enabled,sort_order,is_pinned,pinned_order) VALUES(:id,:profile,:subscription,:name,:protocol,:address,:port,:settings,:enabled,:sort,:pinned,:pinnedOrder)"));
    for(const auto& original:sourceServers){
        Server duplicated=original;
        duplicated.id=serverIds.value(original.id);
        duplicated.profileId=copy.id;
        if(!original.subscriptionId.isNull()){
            const QUuid mappedSubscription=subscriptionIds.value(original.subscriptionId);
            if(mappedSubscription.isNull()){lastError_=QStringLiteral("A source Server references a missing Subscription; Profile duplication was rolled back.");return false;}
            duplicated.subscriptionId=mappedSubscription;
        }
        if(original.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0&&original.settingsJson.trimmed().isEmpty()){
            lastError_=QStringLiteral("A source Chain has no settings; Profile duplication was rolled back.");return false;
        }
        if(!original.settingsJson.trimmed().isEmpty()){
            QJsonParseError parseError;
            const QJsonDocument definition=QJsonDocument::fromJson(original.settingsJson.toUtf8(),&parseError);
            if(parseError.error!=QJsonParseError::NoError||!definition.isObject()){
                lastError_=QStringLiteral("A source Server has invalid settings JSON; Profile duplication was rolled back.");return false;
            }
            QJsonObject mappedDefinition=definition.object();
            if(original.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){
                const auto sourceHopIds=mappedDefinition.value(QStringLiteral("serverIds"));
                if(!sourceHopIds.isArray()){lastError_=QStringLiteral("A source Chain has an invalid Hop list; Profile duplication was rolled back.");return false;}
                QJsonArray mappedIds;QSet<QUuid> seen;
                for(const auto& value:sourceHopIds.toArray()){
                    const QUuid sourceHopId(value.toString());
                    const QUuid mapped=serverIds.value(sourceHopId);
                    if(!value.isString()||sourceHopId.isNull()||seen.contains(sourceHopId)||mapped.isNull()){
                        lastError_=QStringLiteral("A source Chain references a missing, invalid, or duplicate Server; Profile duplication was rolled back.");return false;
                    }
                    seen.insert(sourceHopId);mappedIds.append(mapped.toString(QUuid::WithoutBraces));
                }
                if(mappedIds.size()<2){lastError_=QStringLiteral("A source Chain has fewer than two valid Hops; Profile duplication was rolled back.");return false;}
                mappedDefinition.insert(QStringLiteral("serverIds"),mappedIds);
            }
            if(mappedDefinition.contains(QStringLiteral("dialerServerIds"))){
                const auto sourceDialerIds=mappedDefinition.value(QStringLiteral("dialerServerIds"));
                if(!sourceDialerIds.isArray()){lastError_=QStringLiteral("A source Server has an invalid dial-through list; Profile duplication was rolled back.");return false;}
                QJsonArray mappedDialerIds;QSet<QUuid> seen;
                for(const auto& value:sourceDialerIds.toArray()){
                    const QUuid sourceDialerId(value.toString());
                    const QUuid mapped=serverIds.value(sourceDialerId);
                    if(!value.isString()||sourceDialerId.isNull()||seen.contains(sourceDialerId)||mapped.isNull()){
                        lastError_=QStringLiteral("A source Server references a missing, invalid, or duplicate dial-through Hop; Profile duplication was rolled back.");return false;
                    }
                    seen.insert(sourceDialerId);mappedDialerIds.append(mapped.toString(QUuid::WithoutBraces));
                }
                mappedDefinition.insert(QStringLiteral("dialerServerIds"),mappedDialerIds);
            }
            duplicated.settingsJson=QString::fromUtf8(QJsonDocument(mappedDefinition).toJson(QJsonDocument::Compact));
        }
        insertServer.bindValue(QStringLiteral(":id"),duplicated.id.toString(QUuid::WithoutBraces));
        insertServer.bindValue(QStringLiteral(":profile"),copy.id.toString(QUuid::WithoutBraces));
        insertServer.bindValue(QStringLiteral(":subscription"),duplicated.subscriptionId.isNull()?QVariant():QVariant(duplicated.subscriptionId.toString(QUuid::WithoutBraces)));
        insertServer.bindValue(QStringLiteral(":name"),duplicated.name);
        insertServer.bindValue(QStringLiteral(":protocol"),duplicated.protocol);
        insertServer.bindValue(QStringLiteral(":address"),duplicated.address);
        insertServer.bindValue(QStringLiteral(":port"),duplicated.port);
        bool settingsOk = false;
        const QString storedSettings = sealSettings(duplicated.settingsJson, duplicated.name, &settingsOk);
        if (!settingsOk) return false;
        insertServer.bindValue(QStringLiteral(":settings"),storedSettings);
        insertServer.bindValue(QStringLiteral(":enabled"),duplicated.enabled?1:0);
        insertServer.bindValue(QStringLiteral(":sort"),duplicated.sortOrder);
        insertServer.bindValue(QStringLiteral(":pinned"),duplicated.pinned?1:0);
        insertServer.bindValue(QStringLiteral(":pinnedOrder"),duplicated.pinnedOrder);
        if(!insertServer.exec()){lastError_=insertServer.lastError().text();return false;}
        insertServer.finish();
    }

    if(!database_.commit()){lastError_=database_.lastError().text();return false;}
    transaction.committed=true;
    lastError_.clear();
    if(duplicatedProfile)*duplicatedProfile=copy;
    return true;
}
bool ProfileRepository::removeProfile(const QUuid& id){
    QSqlQuery table(database_);if(!table.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='instances'"))){lastError_=table.lastError().text();return false;}
    if(table.next()){
        QSqlQuery assigned(database_);assigned.prepare(QStringLiteral("SELECT name FROM instances WHERE profile_id=:profile LIMIT 1"));
        assigned.bindValue(QStringLiteral(":profile"),id.toString(QUuid::WithoutBraces));
        if(!assigned.exec()){lastError_=assigned.lastError().text();return false;}
        if(assigned.next()){lastError_=QStringLiteral("Profile is assigned to Instance '%1'. Reassign or remove that Instance before deleting the Profile.").arg(assigned.value(0).toString());return false;}
    }
    QSqlQuery q(database_);q.prepare(QStringLiteral("DELETE FROM profiles WHERE id=:id"));q.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!q.exec()){lastError_=q.lastError().text();return false;}if(q.numRowsAffected()==0){lastError_=QStringLiteral("Profile was not found.");return false;}return true;
}
bool ProfileRepository::saveProfileAndSubscriptionAtomically(const Profile& profile,
                                                                       const Subscription& subscription) {
    if (!database_.isOpen() || profile.id.isNull() || subscription.id.isNull()
        || subscription.profileId != profile.id) {
        lastError_ = QStringLiteral("A valid Profile and its matching initial Subscription are required.");
        return false;
    }
    if (!database_.transaction()) {
        lastError_ = database_.lastError().text();
        return false;
    }
    struct TransactionRollback {
        QSqlDatabase& database;
        bool committed{false};
        ~TransactionRollback() { if (!committed) database.rollback(); }
    } transaction{database_};

    if (!saveProfile(profile) || !saveSubscription(subscription))
        return false;
    if (!database_.commit()) {
        lastError_ = database_.lastError().text();
        return false;
    }
    transaction.committed = true;
    lastError_.clear();
    return true;
}

bool ProfileRepository::saveServer(const Server& x){
    if (!x.credentialsReadable) {
        lastError_ = QStringLiteral("Refusing to overwrite server '%1' because its stored credentials could not be decrypted. Restore the correct OS credential key first.")
            .arg(x.name);
        return false;
    }
    if(!database_.isOpen()||x.id.isNull()||x.profileId.isNull()||x.name.trimmed().isEmpty()||x.protocol.trimmed().isEmpty()||x.address.trimmed().isEmpty()||x.port==0){lastError_=QStringLiteral("Server requires a Profile, name, protocol, address, and valid port.");return false;}
    if (!x.subscriptionId.isNull()) {
        QSqlQuery subscriptionQuery(database_);
        subscriptionQuery.prepare(QStringLiteral(
            "SELECT 1 FROM subscriptions WHERE id=:id AND profile_id=:profile"));
        subscriptionQuery.bindValue(QStringLiteral(":id"), x.subscriptionId.toString(QUuid::WithoutBraces));
        subscriptionQuery.bindValue(QStringLiteral(":profile"), x.profileId.toString(QUuid::WithoutBraces));
        if (!subscriptionQuery.exec()) {
            lastError_ = subscriptionQuery.lastError().text();
            return false;
        }
        if (!subscriptionQuery.next()) {
            lastError_ = QStringLiteral("Server Subscription does not exist in the same Profile.");
            return false;
        }
        subscriptionQuery.finish();
    }
    if(!x.enabled){
        QSqlQuery table(database_);if(!table.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='instances'"))){lastError_=table.lastError().text();return false;}
        if(table.next()){
            QSqlQuery assigned(database_);assigned.prepare(QStringLiteral("SELECT name,server_id,chain_json FROM instances WHERE profile_id=:profile"));
            assigned.bindValue(QStringLiteral(":profile"),x.profileId.toString(QUuid::WithoutBraces));
            if(!assigned.exec()){lastError_=assigned.lastError().text();return false;}
            while(assigned.next()){
                bool referenced=assigned.value(1).toString()==x.id.toString(QUuid::WithoutBraces);
                const auto chain=QJsonDocument::fromJson(assigned.value(2).toString().toUtf8()).array();
                for(const auto& hop:chain)if(hop.toString()==x.id.toString(QUuid::WithoutBraces))referenced=true;
                if(referenced){lastError_=QStringLiteral("Cannot disable a Server assigned to Instance '%1'. Reassign that Instance first.").arg(assigned.value(0).toString());return false;}
            }
        }
        QSqlQuery chains(database_);chains.prepare(QStringLiteral("SELECT name,settings_json FROM servers WHERE profile_id=:profile AND lower(protocol)='chain' AND id<>:id"));
        chains.bindValue(QStringLiteral(":profile"),x.profileId.toString(QUuid::WithoutBraces));chains.bindValue(QStringLiteral(":id"),x.id.toString(QUuid::WithoutBraces));
        if(!chains.exec()){lastError_=chains.lastError().text();return false;}
        while(chains.next()){
            bool settingsOk = false;
            const QString chainSettings = openSettings(chains.value(1).toString(), chains.value(0).toString(), &settingsOk);
            if (!settingsOk) return false;
            QJsonParseError parseError;const auto document=QJsonDocument::fromJson(chainSettings.toUtf8(),&parseError);
            if(parseError.error!=QJsonParseError::NoError||!document.isObject()||!document.object().value(QStringLiteral("serverIds")).isArray()){
                lastError_=QStringLiteral("Cannot safely disable Servers because Proxy Chain '%1' has malformed dependencies.").arg(chains.value(0).toString());return false;
            }
            for(const auto& hop:document.object().value(QStringLiteral("serverIds")).toArray()){
                const QUuid hopId(hop.toString());
                if(!hop.isString()||hopId.isNull()){lastError_=QStringLiteral("Cannot safely disable Servers because Proxy Chain '%1' has an invalid Hop ID.").arg(chains.value(0).toString());return false;}
                if(hopId==x.id){lastError_=QStringLiteral("Cannot disable a Server used by Proxy Chain '%1'. Edit that Chain first.").arg(chains.value(0).toString());return false;}
            }
        }
        chains.finish();
        QSqlQuery dialers(database_);dialers.prepare(QStringLiteral("SELECT name,settings_json FROM servers WHERE profile_id=:profile AND id<>:id AND lower(protocol)<>'chain'"));
        dialers.bindValue(QStringLiteral(":profile"),x.profileId.toString(QUuid::WithoutBraces));dialers.bindValue(QStringLiteral(":id"),x.id.toString(QUuid::WithoutBraces));
        if(!dialers.exec()){lastError_=dialers.lastError().text();return false;}
        while(dialers.next()){
            bool settingsOk = false;
            const QString settingsText = openSettings(dialers.value(1).toString(), dialers.value(0).toString(), &settingsOk);
            if (!settingsOk) return false;
            QJsonObject settings;
            if(!settingsText.trimmed().isEmpty()){
                QJsonParseError parseError;const auto document=QJsonDocument::fromJson(settingsText.toUtf8(),&parseError);
                if(parseError.error!=QJsonParseError::NoError||!document.isObject()){lastError_=QStringLiteral("Cannot safely disable Servers because '%1' has malformed settings.").arg(dialers.value(0).toString());return false;}
                settings=document.object();
            }
            const auto dialerIds=settings.value(QStringLiteral("dialerServerIds"));
            if(!dialerIds.isUndefined()&&!dialerIds.isArray()){lastError_=QStringLiteral("Cannot safely disable Servers because '%1' has malformed dial-through dependencies.").arg(dialers.value(0).toString());return false;}
            for(const auto& hop:dialerIds.toArray()){
                const QUuid hopId(hop.toString());
                if(!hop.isString()||hopId.isNull()){lastError_=QStringLiteral("Cannot safely disable Servers because '%1' has an invalid dial-through Hop ID.").arg(dialers.value(0).toString());return false;}
                if(hopId==x.id){lastError_=QStringLiteral("Cannot disable a Server used as a dial-through Hop by '%1'. Edit that route first.").arg(dialers.value(0).toString());return false;}
            }
        }
    }
    QSqlQuery q(database_);q.prepare(QStringLiteral("INSERT INTO servers(id,profile_id,subscription_id,name,protocol,address,port,settings_json,enabled,sort_order,is_pinned,pinned_order) VALUES(:id,:profile,:subscription,:name,:protocol,:address,:port,:settings,:enabled,:order,:pinned,:pinned_order) ON CONFLICT(id) DO UPDATE SET profile_id=excluded.profile_id,subscription_id=excluded.subscription_id,name=excluded.name,protocol=excluded.protocol,address=excluded.address,port=excluded.port,settings_json=excluded.settings_json,enabled=excluded.enabled,sort_order=excluded.sort_order,is_pinned=excluded.is_pinned,pinned_order=excluded.pinned_order,updated_at=CURRENT_TIMESTAMP"));
    q.bindValue(QStringLiteral(":id"),x.id.toString(QUuid::WithoutBraces));q.bindValue(QStringLiteral(":profile"),x.profileId.toString(QUuid::WithoutBraces));
    q.bindValue(QStringLiteral(":subscription"),x.subscriptionId.isNull()?QVariant():QVariant(x.subscriptionId.toString(QUuid::WithoutBraces)));
    q.bindValue(QStringLiteral(":name"),x.name.trimmed());q.bindValue(QStringLiteral(":protocol"),x.protocol.trimmed().toLower());q.bindValue(QStringLiteral(":address"),x.address.trimmed());q.bindValue(QStringLiteral(":port"),x.port);
    bool settingsOk = false;
    const QString storedSettings = sealSettings(x.settingsJson, x.name, &settingsOk);
    if (!settingsOk) return false;
    q.bindValue(QStringLiteral(":settings"),storedSettings);q.bindValue(QStringLiteral(":enabled"),x.enabled?1:0);q.bindValue(QStringLiteral(":order"),x.sortOrder);q.bindValue(QStringLiteral(":pinned"),x.pinned?1:0);q.bindValue(QStringLiteral(":pinned_order"),x.pinnedOrder);
    if(!q.exec()){lastError_=q.lastError().text();return false;}return true;
}
bool ProfileRepository::saveServersAtomically(const QList<Server>& servers) {
    if (!database_.isOpen()) {
        lastError_ = QStringLiteral("Profile database is not open.");
        return false;
    }
    if (servers.isEmpty()) {
        lastError_.clear();
        return true;
    }

    QSet<QUuid> ids;
    QUuid profileId;
    for (const Server& server : servers) {
        if (server.id.isNull() || server.profileId.isNull() ||
            server.name.trimmed().isEmpty() || server.protocol.trimmed().isEmpty() ||
            server.address.trimmed().isEmpty() || server.port == 0) {
            lastError_ = QStringLiteral("Import contains a Server with incomplete identity or endpoint fields.");
            return false;
        }
        if (ids.contains(server.id)) {
            lastError_ = QStringLiteral("Import contains duplicate Server IDs.");
            return false;
        }
        ids.insert(server.id);
        if (profileId.isNull()) profileId = server.profileId;
        else if (profileId != server.profileId) {
            lastError_ = QStringLiteral("Servers from different Profiles cannot be imported atomically.");
            return false;
        }
    }

    if (!database_.transaction()) {
        lastError_ = database_.lastError().text();
        return false;
    }
    for (const Server& server : servers) {
        if (!saveServer(server)) {
            const QString error = lastError_;
            database_.rollback();
            lastError_ = error;
            return false;
        }
    }
    if (!database_.commit()) {
        lastError_ = database_.lastError().text();
        database_.rollback();
        return false;
    }
    lastError_.clear();
    return true;
}
bool ProfileRepository::saveProfileAndServersAtomically(const Profile& profile, const QList<Server>& servers) {
    if (!database_.isOpen() || profile.id.isNull() || profile.name.trimmed().isEmpty()) {
        lastError_ = QStringLiteral("Profile import requires a valid Profile ID and non-empty name.");
        return false;
    }
    if (servers.isEmpty()) {
        lastError_ = QStringLiteral("Profile import contains no Servers to save.");
        return false;
    }
    QSet<QUuid> ids;
    for (const Server& server : servers) {
        if (server.id.isNull() || server.profileId != profile.id ||
            server.name.trimmed().isEmpty() || server.protocol.trimmed().isEmpty() ||
            server.address.trimmed().isEmpty() || server.port == 0 || ids.contains(server.id)) {
            lastError_ = QStringLiteral("Profile import contains a Server with incomplete fields, duplicate IDs, or a mismatched Profile.");
            return false;
        }
        ids.insert(server.id);
    }
    if (!database_.transaction()) {
        lastError_ = database_.lastError().text();
        return false;
    }
    if (!saveProfile(profile)) {
        const QString error = lastError_;
        database_.rollback();
        lastError_ = error;
        return false;
    }
    for (const Server& server : servers) {
        if (!saveServer(server)) {
            const QString error = lastError_;
            database_.rollback();
            lastError_ = error;
            return false;
        }
    }
    if (!database_.commit()) {
        lastError_ = database_.lastError().text();
        database_.rollback();
        return false;
    }
    lastError_.clear();
    return true;
}
bool ProfileRepository::removeServer(const QUuid& id){return removeServers({id});}
bool ProfileRepository::removeServers(const QList<QUuid>& ids){
    if(ids.isEmpty()){lastError_=QStringLiteral("No Servers were selected for removal.");return false;}
    QSet<QUuid> selectedIds;
    for(const auto& id:ids)if(id.isNull()||selectedIds.contains(id)){lastError_=QStringLiteral("Server removal contains an invalid or duplicate ID.");return false;}else selectedIds.insert(id);
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    struct TransactionRollback {QSqlDatabase& database;bool committed{false};~TransactionRollback(){if(!committed)database.rollback();}} transaction{database_};
    QUuid profileId;
    for(const auto& id:ids){
        QSqlQuery target(database_);target.prepare(QStringLiteral("SELECT profile_id FROM servers WHERE id=:id"));target.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
        if(!target.exec()||!target.next()){lastError_=target.lastError().text().isEmpty()?QStringLiteral("A selected Server no longer exists."):target.lastError().text();return false;}
        const QUuid owner(target.value(0).toString());
        if(profileId.isNull())profileId=owner;else if(owner!=profileId){lastError_=QStringLiteral("Servers from different Profiles cannot be removed in one operation.");return false;}
    }
    QSqlQuery instanceTable(database_);
    if(!instanceTable.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='instances'"))){lastError_=instanceTable.lastError().text();return false;}
    if(instanceTable.next()){
        QSqlQuery assigned(database_);assigned.prepare(QStringLiteral("SELECT name,server_id,chain_json FROM instances WHERE profile_id=:profile"));
        assigned.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
        if(!assigned.exec()){lastError_=assigned.lastError().text();return false;}
        while(assigned.next()){
            bool referenced=selectedIds.contains(QUuid(assigned.value(1).toString()));
            const auto instanceHops=QJsonDocument::fromJson(assigned.value(2).toString().toUtf8()).array();
            for(const auto& hop:instanceHops)if(selectedIds.contains(QUuid(hop.toString())))referenced=true;
            if(referenced){lastError_=QStringLiteral("Cannot remove selected Servers because one is assigned to Instance '%1'. Reassign that Instance first.").arg(assigned.value(0).toString());assigned.finish();return false;}
        }
    }
    QSqlQuery chains(database_);chains.prepare(QStringLiteral("SELECT id,name,settings_json FROM servers WHERE profile_id=:profile AND lower(protocol)='chain'"));
    chains.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
    if(!chains.exec()){lastError_=chains.lastError().text();return false;}
    while(chains.next()){
        const QUuid chainId(chains.value(0).toString());
        if(selectedIds.contains(chainId))continue;
        bool settingsOk = false;
        const QString chainSettings = openSettings(chains.value(2).toString(), chains.value(1).toString(), &settingsOk);
        if (!settingsOk) { chains.finish(); return false; }
        QJsonParseError parseError;const auto definition=QJsonDocument::fromJson(chainSettings.toUtf8(),&parseError);
        if(parseError.error!=QJsonParseError::NoError||!definition.isObject()||!definition.object().value(QStringLiteral("serverIds")).isArray()){lastError_=QStringLiteral("Cannot safely remove Servers because Proxy Chain '%1' has malformed dependencies.").arg(chains.value(1).toString());chains.finish();return false;}
        for(const auto& hop:definition.object().value(QStringLiteral("serverIds")).toArray()){
            const QUuid hopId(hop.toString());
            if(!hop.isString()||hopId.isNull()){lastError_=QStringLiteral("Cannot safely remove Servers because Proxy Chain '%1' has an invalid Hop ID.").arg(chains.value(1).toString());chains.finish();return false;}
            if(selectedIds.contains(hopId)){
                lastError_=QStringLiteral("Cannot remove selected Servers because one is a Hop in Proxy Chain '%1'. Include that Chain in the same removal or edit it first.").arg(chains.value(1).toString());
                chains.finish();return false;
            }
        }
    }
    chains.finish();
    QSqlQuery dialers(database_);dialers.prepare(QStringLiteral("SELECT id,name,settings_json FROM servers WHERE profile_id=:profile AND lower(protocol)<>'chain'"));
    dialers.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
    if(!dialers.exec()){lastError_=dialers.lastError().text();return false;}
    while(dialers.next()){
        if(selectedIds.contains(QUuid(dialers.value(0).toString())))continue;
        bool settingsOk = false;
        const QString settingsText = openSettings(dialers.value(2).toString(), dialers.value(1).toString(), &settingsOk);
        if (!settingsOk) { dialers.finish(); return false; }
        QJsonObject settings;
        if(!settingsText.trimmed().isEmpty()){
            QJsonParseError parseError;const auto document=QJsonDocument::fromJson(settingsText.toUtf8(),&parseError);
            if(parseError.error!=QJsonParseError::NoError||!document.isObject()){lastError_=QStringLiteral("Cannot safely remove Servers because '%1' has malformed settings.").arg(dialers.value(1).toString());dialers.finish();return false;}
            settings=document.object();
        }
        const auto dialerIds=settings.value(QStringLiteral("dialerServerIds"));
        if(!dialerIds.isUndefined()&&!dialerIds.isArray()){lastError_=QStringLiteral("Cannot safely remove Servers because '%1' has malformed dial-through dependencies.").arg(dialers.value(1).toString());dialers.finish();return false;}
        for(const auto& hop:dialerIds.toArray()){
            const QUuid hopId(hop.toString());
            if(!hop.isString()||hopId.isNull()){lastError_=QStringLiteral("Cannot safely remove Servers because '%1' has an invalid dial-through Hop ID.").arg(dialers.value(1).toString());dialers.finish();return false;}
            if(selectedIds.contains(hopId)){
                lastError_=QStringLiteral("Cannot remove selected Servers because one is a dial-through Hop used by '%1'. Edit or remove that route first.").arg(dialers.value(1).toString());
                dialers.finish();return false;
            }
        }
    }
    dialers.finish();
    for(const auto& id:ids){
        QSqlQuery remove(database_);remove.prepare(QStringLiteral("DELETE FROM servers WHERE id=:id"));remove.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
        if(!remove.exec()||remove.numRowsAffected()!=1){lastError_=remove.lastError().text().isEmpty()?QStringLiteral("A selected Server could not be removed."):remove.lastError().text();return false;}
    }
    if(!database_.commit()){lastError_=database_.lastError().text();database_.rollback();return false;}
    transaction.committed=true;lastError_.clear();return true;
}
bool ProfileRepository::setServerPinned(const QUuid& id,bool pinned){
    if(id.isNull()){lastError_=QStringLiteral("Server ID is invalid.");return false;}
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    QSqlQuery query(database_);
    if(pinned){
        query.prepare(QStringLiteral("UPDATE servers SET is_pinned=1,pinned_order=(SELECT COALESCE(MAX(pinned_order),-1)+1 FROM servers WHERE is_pinned=1 AND profile_id=(SELECT profile_id FROM servers WHERE id=:id)),updated_at=CURRENT_TIMESTAMP WHERE id=:id"));
    }else{
        query.prepare(QStringLiteral("UPDATE servers SET is_pinned=0,pinned_order=0,updated_at=CURRENT_TIMESTAMP WHERE id=:id"));
    }
    query.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!query.exec()){lastError_=query.lastError().text();database_.rollback();return false;}
    if(query.numRowsAffected()==0){lastError_=QStringLiteral("Server was not found.");database_.rollback();return false;}
    if(!database_.commit()){lastError_=database_.lastError().text();database_.rollback();return false;}
    lastError_.clear();
    return true;
}
bool ProfileRepository::reorderPinnedServers(const QUuid& profileId,const QList<QUuid>& orderedServerIds){
    if(profileId.isNull()){lastError_=QStringLiteral("Profile ID is invalid.");return false;}
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    QSet<QUuid> pinnedIds;
    QSqlQuery current(database_);
    current.prepare(QStringLiteral("SELECT id FROM servers WHERE profile_id=:profile AND is_pinned=1"));
    current.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
    if(!current.exec()){lastError_=current.lastError().text();database_.rollback();return false;}
    while(current.next()) pinnedIds.insert(QUuid(current.value(0).toString()));
    current.finish();
    if(orderedServerIds.size()!=pinnedIds.size()){
        lastError_=QStringLiteral("Pinned reorder must include every pinned Server in the selected Profile exactly once.");
        database_.rollback();return false;
    }
    QSet<QUuid> uniqueIds;
    QSqlQuery update(database_);
    update.prepare(QStringLiteral("UPDATE servers SET pinned_order=:order,updated_at=CURRENT_TIMESTAMP WHERE id=:id AND profile_id=:profile AND is_pinned=1"));
    for(qsizetype index=0;index<orderedServerIds.size();++index){
        const QUuid id=orderedServerIds.at(index);
        if(id.isNull()||uniqueIds.contains(id)||!pinnedIds.contains(id)){lastError_=QStringLiteral("Pinned order must contain only unique pinned Server IDs from the selected Profile.");database_.rollback();return false;}
        uniqueIds.insert(id);
        update.bindValue(QStringLiteral(":order"),static_cast<int>(index));
        update.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
        update.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
        if(!update.exec()||update.numRowsAffected()!=1){lastError_=update.lastError().text().isEmpty()?QStringLiteral("Every reordered server must be pinned and belong to the selected Profile."):update.lastError().text();database_.rollback();return false;}
        update.finish();
    }
    if(!database_.commit()){lastError_=database_.lastError().text();database_.rollback();return false;}
    return true;
}
bool ProfileRepository::replaceSubscriptionServers(const QUuid& subscriptionId,const QUuid& profileId,const QList<Server>& incoming){
    lastError_.clear();
    // Build a map of existing subscription servers by their unique identity key
    // This allows preserving IDs for servers that haven't changed
    const auto normalizeSettings=[](const QString& json){
        return json.trimmed().isEmpty() ? QStringLiteral("{}") : json;
    };
    const auto serverKey=[&normalizeSettings](const Server& s){
        return s.protocol.toLower()+QLatin1Char('|')+s.address.toLower()+QLatin1Char('|')+QString::number(s.port)+QLatin1Char('|')+normalizeSettings(s.settingsJson);
    };
    
    // One identity key may legitimately describe multiple feed entries. Keep
    // every matching ID and consume each at most once during this refresh.
    QHash<QString, QList<QUuid>> existingServerIds; // key -> ordered IDs
    QHash<QUuid, QPair<bool,int>> pinnedState;
    
    QSqlQuery existing(database_);
    existing.prepare(QStringLiteral("SELECT id,protocol,address,port,settings_json,is_pinned,pinned_order,name FROM servers WHERE subscription_id=:id ORDER BY id"));
    existing.bindValue(QStringLiteral(":id"),subscriptionId.toString(QUuid::WithoutBraces));
    if(!existing.exec()){lastError_=existing.lastError().text();return false;}
    while(existing.next()){
        const QUuid id=QUuid(existing.value(0).toString());
        bool settingsOk = false;
        const QString existingSettings = openSettings(existing.value(4).toString(), existing.value(7).toString(), &settingsOk);
        if (!settingsOk) { existing.finish(); return false; }
        const QString key=existing.value(1).toString().toLower()+QLatin1Char('|')
            +existing.value(2).toString().toLower()+QLatin1Char('|')
            +QString::number(existing.value(3).toInt())+QLatin1Char('|')
            +normalizeSettings(existingSettings);
        existingServerIds[key].append(id);
        pinnedState.insert(id, qMakePair(existing.value(5).toBool(), existing.value(6).toInt()));
    }
    existing.finish();
    
    // Skip entries that already live in Favorites (pinned servers without subscription)
    QSet<QString> favoriteKeys; QSet<QUuid> favoriteIds;
    const auto profileServers = servers(profileId);
    if (!lastError_.isEmpty()) return false;
    for(const auto& s:profileServers){
        if(s.pinned && s.subscriptionId.isNull()){
            favoriteKeys.insert(serverKey(s));
            favoriteIds.insert(s.id);
        }
    }
    
    // Build the final list, preserving IDs where possible
    QList<Server> list;
    for(const auto& s: incoming){
        const QString k = serverKey(s);
        if(favoriteKeys.contains(k) || favoriteIds.contains(s.id)){
            continue; // Skip favorites
        }
        Server server = s;
        // Preserve ID if this server already exists in the subscription
        auto it = existingServerIds.find(k);
        if(it != existingServerIds.end() && !it.value().isEmpty()){
            server.id = it.value().takeFirst(); // Preserve each matching ID exactly once.
            if(it.value().isEmpty())
                existingServerIds.erase(it);
        }
        // If no existing ID and incoming has no ID, a new one will be generated by saveServer
        list.append(server);
    }
    
    if(subscriptionId.isNull()||profileId.isNull()||list.isEmpty()){
        lastError_=QStringLiteral("A subscription refresh must contain at least one valid server.");
        return false;
    }
    if(!database_.transaction()){
        lastError_=database_.lastError().text();
        return false;
    }
    
    // Collect incoming IDs for chain/instance validation
    QSet<QUuid> incomingIds;
    for(const auto& server:list){
        if(!server.id.isNull()){
            if(incomingIds.contains(server.id)){
                lastError_=QStringLiteral("Subscription refresh was not applied because multiple incoming servers share the same ID.");
                database_.rollback();
                return false;
            }
            incomingIds.insert(server.id);
        }
    }
    
    // Validate: ensure no protected chain hops are being removed
    QSqlQuery chains(database_);
    chains.prepare(QStringLiteral("SELECT name,settings_json FROM servers WHERE profile_id=:profile AND lower(protocol)='chain'"));
    chains.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
    if(!chains.exec()){
        lastError_=chains.lastError().text();
        database_.rollback();
        return false;
    }
    while(chains.next()){
        bool settingsOk = false;
        const QString chainSettings = openSettings(chains.value(1).toString(), chains.value(0).toString(), &settingsOk);
        if (!settingsOk) { chains.finish(); database_.rollback(); return false; }
        const auto definition=QJsonDocument::fromJson(chainSettings.toUtf8()).object();
        for(const auto& hop:definition.value(QStringLiteral("serverIds")).toArray()){
            const QUuid hopId(hop.toString());
            if(pinnedState.contains(hopId) && !incomingIds.contains(hopId)){
                lastError_=QStringLiteral("Subscription refresh was not applied because server '%1' is a hop in Proxy Chain '%2'. Edit or remove that Chain first.")
                    .arg(hopId.toString(QUuid::WithoutBraces), chains.value(0).toString());
                chains.finish();
                database_.rollback();
                return false;
            }
        }
    }
    chains.finish();
    
    // Validate: ensure no assigned instance servers/hops are being removed
    QSqlQuery instanceTable(database_);
    if(!instanceTable.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='instances'"))){
        lastError_=instanceTable.lastError().text();
        database_.rollback();
        return false;
    }
    const bool hasInstanceTable=instanceTable.next();
    instanceTable.finish();
    
    if(hasInstanceTable){
        QSqlQuery assigned(database_);
        assigned.prepare(QStringLiteral("SELECT name,server_id,chain_json FROM instances WHERE profile_id=:profile"));
        assigned.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
        if(!assigned.exec()){
            lastError_=assigned.lastError().text();
            database_.rollback();
            return false;
        }
        while(assigned.next()){
            const QString instanceName=assigned.value(0).toString();
            const QUuid serverId(assigned.value(1).toString());
            if(pinnedState.contains(serverId) && !incomingIds.contains(serverId)){
                lastError_=QStringLiteral("Subscription refresh was not applied because server '%1' is assigned to Instance '%2'. Reassign that Instance first.")
                    .arg(serverId.toString(QUuid::WithoutBraces), instanceName);
                assigned.finish();
                database_.rollback();
                return false;
            }
            const auto instanceHops=QJsonDocument::fromJson(assigned.value(2).toString().toUtf8()).array();
            for(const auto& hop:instanceHops){
                const QUuid hopId(hop.toString());
                if(pinnedState.contains(hopId) && !incomingIds.contains(hopId)){
                    lastError_=QStringLiteral("Subscription refresh was not applied because server '%1' is used by the Chain assigned to Instance '%2'. Reassign that Instance first.")
                        .arg(hopId.toString(QUuid::WithoutBraces), instanceName);
                    assigned.finish();
                    database_.rollback();
                    return false;
                }
            }
        }
        assigned.finish();
    }
    
    // Remove only servers absent from the refreshed feed. Updating retained
    // IDs in place is essential: deleting and re-inserting even the same ID
    // triggers ON DELETE CASCADE and destroys its test history/results.
    QSqlQuery remove(database_);
    remove.prepare(QStringLiteral("DELETE FROM servers WHERE id=:id AND subscription_id=:subscription"));
    for(auto it=pinnedState.cbegin();it!=pinnedState.cend();++it){
        if(incomingIds.contains(it.key()))
            continue;
        remove.bindValue(QStringLiteral(":id"),it.key().toString(QUuid::WithoutBraces));
        remove.bindValue(QStringLiteral(":subscription"),subscriptionId.toString(QUuid::WithoutBraces));
        if(!remove.exec()){
            lastError_=remove.lastError().text();
            database_.rollback();
            return false;
        }
    }
    
    // Save new/updated servers
    for(auto server:list){
        server.profileId=profileId;
        server.subscriptionId=subscriptionId;
        const auto pinned=pinnedState.constFind(server.id);
        if(pinned!=pinnedState.cend()){
            server.pinned=pinned->first;
            server.pinnedOrder=pinned->second;
        }
        if(!saveServer(server)){
            database_.rollback();
            return false;
        }
    }
    
    if(!database_.commit()){
        lastError_=database_.lastError().text();
        database_.rollback();
        return false;
    }
    return true;
}
bool ProfileRepository::saveSubscription(const Subscription& x){
    const QUrl url(x.url);
    if(!database_.isOpen()||x.id.isNull()||x.profileId.isNull()||x.name.trimmed().isEmpty()||!url.isValid()||url.host().isEmpty()||(url.scheme()!=QStringLiteral("http")&&url.scheme()!=QStringLiteral("https"))||x.updateIntervalMinutes<5||x.updateIntervalMinutes>10080){lastError_=QStringLiteral("Subscription requires a name, HTTP(S) URL, Profile, and interval from 5 to 10080 minutes.");return false;}
    QSqlQuery q(database_);q.prepare(QStringLiteral("INSERT INTO subscriptions(id,profile_id,name,url,enabled,update_interval_minutes,last_updated_utc) VALUES(:id,:profile,:name,:url,:enabled,:interval,:updated) ON CONFLICT(id) DO UPDATE SET profile_id=excluded.profile_id,name=excluded.name,url=excluded.url,enabled=excluded.enabled,update_interval_minutes=excluded.update_interval_minutes,last_updated_utc=CASE WHEN subscriptions.url<>excluded.url THEN '' ELSE subscriptions.last_updated_utc END,updated_at=CURRENT_TIMESTAMP"));
    q.bindValue(QStringLiteral(":id"),x.id.toString(QUuid::WithoutBraces));q.bindValue(QStringLiteral(":profile"),x.profileId.toString(QUuid::WithoutBraces));q.bindValue(QStringLiteral(":name"),x.name.trimmed());q.bindValue(QStringLiteral(":url"),x.url.trimmed());q.bindValue(QStringLiteral(":enabled"),x.enabled?1:0);q.bindValue(QStringLiteral(":interval"),x.updateIntervalMinutes);q.bindValue(QStringLiteral(":updated"),x.lastUpdatedUtc.isEmpty()?QStringLiteral(""):x.lastUpdatedUtc);
    if(!q.exec()){lastError_=q.lastError().text();return false;}return true;
}
bool ProfileRepository::removeSubscription(const QUuid& id){
    if(id.isNull()){lastError_=QStringLiteral("Subscription ID is invalid.");return false;}
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    QSqlQuery subscription(database_);
    subscription.prepare(QStringLiteral("SELECT profile_id FROM subscriptions WHERE id=:id"));
    subscription.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!subscription.exec()){lastError_=subscription.lastError().text();database_.rollback();return false;}
    if(!subscription.next()){lastError_=QStringLiteral("Subscription was not found.");database_.rollback();return false;}
    const QUuid profileId(subscription.value(0).toString());
    subscription.finish();

    QSet<QUuid> ownedServerIds;
    QSqlQuery servers(database_);
    servers.prepare(QStringLiteral("SELECT id FROM servers WHERE subscription_id=:id"));
    servers.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!servers.exec()){lastError_=servers.lastError().text();database_.rollback();return false;}
    while(servers.next())ownedServerIds.insert(QUuid(servers.value(0).toString()));
    servers.finish();

    QSqlQuery instanceTable(database_);
    if(!instanceTable.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='instances'"))){
        lastError_=instanceTable.lastError().text();database_.rollback();return false;
    }
    const bool hasInstanceTable=instanceTable.next();
    instanceTable.finish();
    if(hasInstanceTable){
        QSqlQuery assigned(database_);
        assigned.prepare(QStringLiteral("SELECT name,server_id,chain_json FROM instances WHERE profile_id=:profile"));
        assigned.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
        if(!assigned.exec()){lastError_=assigned.lastError().text();database_.rollback();return false;}
        while(assigned.next()){
            const QString instanceName=assigned.value(0).toString();
            const QUuid serverId(assigned.value(1).toString());
            if(ownedServerIds.contains(serverId)){
                lastError_=QStringLiteral("Cannot remove Subscription because server '%1' is assigned to Instance '%2'. Reassign that Instance first.")
                    .arg(serverId.toString(QUuid::WithoutBraces),instanceName);
                assigned.finish();database_.rollback();return false;
            }
            const auto instanceHops=QJsonDocument::fromJson(assigned.value(2).toString().toUtf8()).array();
            for(const auto& hop:instanceHops){
                const QUuid hopId(hop.toString());
                if(ownedServerIds.contains(hopId)){
                    lastError_=QStringLiteral("Cannot remove Subscription because server '%1' is used by the Chain assigned to Instance '%2'. Reassign that Instance first.")
                        .arg(hopId.toString(QUuid::WithoutBraces),instanceName);
                    assigned.finish();database_.rollback();return false;
                }
            }
        }
        assigned.finish();
    }

    QSqlQuery chains(database_);
    chains.prepare(QStringLiteral("SELECT name,settings_json FROM servers WHERE profile_id=:profile AND lower(protocol)='chain'"));
    chains.bindValue(QStringLiteral(":profile"),profileId.toString(QUuid::WithoutBraces));
    if(!chains.exec()){lastError_=chains.lastError().text();database_.rollback();return false;}
    while(chains.next()){
        bool settingsOk = false;
        const QString chainSettings = openSettings(chains.value(1).toString(), chains.value(0).toString(), &settingsOk);
        if (!settingsOk) { chains.finish(); database_.rollback(); return false; }
        const auto definition=QJsonDocument::fromJson(chainSettings.toUtf8()).object();
        for(const auto& hop:definition.value(QStringLiteral("serverIds")).toArray()){
            const QUuid hopId(hop.toString());
            if(ownedServerIds.contains(hopId)){
                lastError_=QStringLiteral("Cannot remove Subscription because one of its servers is a hop in Proxy Chain '%1'. Edit or remove that Chain first.")
                    .arg(chains.value(0).toString());
                chains.finish();database_.rollback();return false;
            }
        }
    }
    chains.finish();

    QSqlQuery removeServers(database_);
    removeServers.prepare(QStringLiteral("DELETE FROM servers WHERE subscription_id=:id"));
    removeServers.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!removeServers.exec()){lastError_=removeServers.lastError().text();database_.rollback();return false;}
    QSqlQuery removeSubscription(database_);
    removeSubscription.prepare(QStringLiteral("DELETE FROM subscriptions WHERE id=:id"));
    removeSubscription.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!removeSubscription.exec()){lastError_=removeSubscription.lastError().text();database_.rollback();return false;}
    if(removeSubscription.numRowsAffected()==0){lastError_=QStringLiteral("Subscription was not found.");database_.rollback();return false;}
    if(!database_.commit()){lastError_=database_.lastError().text();database_.rollback();return false;}
    return true;
}
bool ProfileRepository::markSubscriptionUpdated(const QUuid& id,const QString& time){
    QSqlQuery q(database_);q.prepare(QStringLiteral("UPDATE subscriptions SET last_updated_utc=:time,updated_at=CURRENT_TIMESTAMP WHERE id=:id"));q.bindValue(QStringLiteral(":time"),time);q.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));
    if(!q.exec()){lastError_=q.lastError().text();return false;}if(q.numRowsAffected()==0){lastError_=QStringLiteral("Subscription was not found.");return false;}return true;
}

QJsonDocument ProfileRepository::exportChain(const QUuid& profileId,const QUuid& chainId)const{
    lastError_.clear();
    if(profileId.isNull()||chainId.isNull()){lastError_=QStringLiteral("A Profile and Chain ID are required.");return {};}
    const auto allServers=servers(profileId);
    if(!lastError_.isEmpty())return {};
    const auto chainIt=std::find_if(allServers.cbegin(),allServers.cend(),[&](const Server& server){return server.id==chainId&&server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0;});
    if(chainIt==allServers.cend()){lastError_=QStringLiteral("Proxy Chain was not found in the selected Profile.");return {};}
    QJsonParseError parseError;
    const auto settingsDocument=QJsonDocument::fromJson(chainIt->settingsJson.toUtf8(),&parseError);
    if(parseError.error!=QJsonParseError::NoError||!settingsDocument.isObject()){lastError_=QStringLiteral("Proxy Chain settings are malformed.");return {};}
    const auto ids=settingsDocument.object().value(QStringLiteral("serverIds")).toArray();
    if(ids.size()<2){lastError_=QStringLiteral("A Proxy Chain must contain at least two Hops.");return {};}
    const auto resolution=resolveChainServers(allServers,*chainIt);
    if(!resolution.ok()){lastError_=QStringLiteral("Cannot export Proxy Chain '%1': %2").arg(chainIt->name,resolution.error);return {};}
    QJsonArray hops;
    for(const auto& hop:resolution.servers){
        QJsonParseError hopError;
        const auto hopSettings=QJsonDocument::fromJson(hop.settingsJson.toUtf8(),&hopError);
        if(hopError.error!=QJsonParseError::NoError||!hopSettings.isObject()){lastError_=QStringLiteral("Proxy Chain dependency '%1' has malformed settings.").arg(hop.name);return {};}
        hops.append(QJsonObject{
            {QStringLiteral("sourceId"),hop.id.toString(QUuid::WithoutBraces)},
            {QStringLiteral("name"),hop.name},
            {QStringLiteral("protocol"),hop.protocol},
            {QStringLiteral("address"),hop.address},
            {QStringLiteral("port"),static_cast<int>(hop.port)},
            {QStringLiteral("settings"),hopSettings.object()},
            {QStringLiteral("enabled"),hop.enabled}
        });
    }
    lastError_.clear();
    return QJsonDocument(QJsonObject{
        {QStringLiteral("format"),QStringLiteral("coredeck.proxy-chain")},
        {QStringLiteral("version"),2},
        {QStringLiteral("chain"),QJsonObject{
            {QStringLiteral("name"),chainIt->name},
            {QStringLiteral("settings"),settingsDocument.object()},
            {QStringLiteral("pinned"),chainIt->pinned}
        }},
        {QStringLiteral("hops"),hops}
    });
}

bool ProfileRepository::importChain(const QUuid& profileId,const QJsonDocument& archive,QUuid* importedChainId){
    lastError_.clear();
    if(importedChainId)*importedChainId={};
    if(!database_.isOpen()||profileId.isNull()||!archive.isObject()){
        lastError_=QStringLiteral("Import requires an open database, a target Profile, and a JSON object.");return false;
    }
    const auto root=archive.object();
    const int version=root.value(QStringLiteral("version")).toInt();
    if(root.value(QStringLiteral("format")).toString()!=QStringLiteral("coredeck.proxy-chain")||(version!=1&&version!=2)){
        lastError_=QStringLiteral("Unsupported Proxy Chain archive format or version.");return false;
    }
    const auto chainObject=root.value(QStringLiteral("chain")).toObject();
    const QString requestedName=chainObject.value(QStringLiteral("name")).toString().trimmed();
    const auto originalSettings=chainObject.value(QStringLiteral("settings")).toObject();
    const auto hopArray=root.value(QStringLiteral("hops")).toArray();
    const auto sourceIds=originalSettings.value(QStringLiteral("serverIds")).toArray();
    if(requestedName.isEmpty()||sourceIds.size()<2||hopArray.size()<sourceIds.size()){
        lastError_=QStringLiteral("Proxy Chain archive is incomplete: its name and every ordered Hop dependency are required.");return false;
    }
    QSet<QUuid> sourceIdSet;
    for(const auto& value:sourceIds){
        const QUuid id(value.toString());
        if(!value.isString()||id.isNull()||sourceIdSet.contains(id)){lastError_=QStringLiteral("Proxy Chain archive contains an invalid or duplicate ordered Hop ID.");return false;}
        sourceIdSet.insert(id);
    }
    QHash<QUuid,QJsonObject> hopDefinitions;
    QList<Server> sourceServers;
    const QUuid sourceProfileId=QUuid::createUuid();
    for(const auto& value:hopArray){
        if(!value.isObject()){lastError_=QStringLiteral("Proxy Chain archive contains a malformed dependency.");return false;}
        const auto object=value.toObject();
        const QUuid sourceId(object.value(QStringLiteral("sourceId")).toString());
        const QString name=object.value(QStringLiteral("name")).toString().trimmed();
        const QString protocol=object.value(QStringLiteral("protocol")).toString().trimmed().toLower();
        const QString address=object.value(QStringLiteral("address")).toString().trimmed();
        const int port=object.value(QStringLiteral("port")).toInt();
        const auto settings=object.value(QStringLiteral("settings"));
        if(sourceId.isNull()||hopDefinitions.contains(sourceId)||name.isEmpty()||protocol.isEmpty()||protocol==QStringLiteral("chain")||address.isEmpty()||port<1||port>65535||!object.value(QStringLiteral("enabled")).toBool()||!settings.isObject()){
            lastError_=QStringLiteral("Proxy Chain archive contains an invalid, disabled, or unsupported dependency.");return false;
        }
        hopDefinitions.insert(sourceId,object);
        Server source;source.id=sourceId;source.profileId=sourceProfileId;source.name=name;source.protocol=protocol;source.address=address;source.port=static_cast<quint16>(port);
        source.settingsJson=QString::fromUtf8(QJsonDocument(settings.toObject()).toJson(QJsonDocument::Compact));source.enabled=true;
        sourceServers.append(source);
    }
    for(const auto& value:sourceIds)if(!hopDefinitions.contains(QUuid(value.toString()))){
        lastError_=QStringLiteral("Proxy Chain archive is missing a referenced ordered Hop.");return false;
    }
    Server sourceChain;sourceChain.id=QUuid::createUuid();sourceChain.profileId=sourceProfileId;sourceChain.name=requestedName;sourceChain.protocol=QStringLiteral("chain");
    sourceChain.address=QStringLiteral("chain");sourceChain.port=1;sourceChain.enabled=true;
    sourceChain.settingsJson=QString::fromUtf8(QJsonDocument(originalSettings).toJson(QJsonDocument::Compact));
    const auto dependencyResolution=resolveChainServers(sourceServers,sourceChain);
    if(!dependencyResolution.ok()){
        lastError_=QStringLiteral("Proxy Chain archive has an invalid dependency graph: %1").arg(dependencyResolution.error);return false;
    }
    if(dependencyResolution.servers.size()!=hopDefinitions.size()){
        lastError_=QStringLiteral("Proxy Chain archive contains unused or unrelated dependency entries.");return false;
    }

    QSqlQuery profileQuery(database_);profileQuery.prepare(QStringLiteral("SELECT 1 FROM profiles WHERE id=:id"));
    profileQuery.bindValue(QStringLiteral(":id"),profileId.toString(QUuid::WithoutBraces));
    if(!profileQuery.exec()||!profileQuery.next()){lastError_=profileQuery.lastError().text().isEmpty()?QStringLiteral("Target Profile was not found."):profileQuery.lastError().text();return false;}
    profileQuery.finish();
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    struct TransactionRollback {QSqlDatabase& database;bool committed{false};~TransactionRollback(){if(!committed)database.rollback();}} transaction{database_};

    lastError_.clear();
    const auto existingServers=servers(profileId);
    if(!lastError_.isEmpty())return false;
    QHash<QUuid,QUuid> mappedIds;
    QSet<QUuid> mappedTargetIds;
    QSet<QString> usedNames;
    int nextOrder=0;int nextPinnedOrder=0;
    for(const auto& server:existingServers){
        usedNames.insert(server.name.toCaseFolded());nextOrder=qMax(nextOrder,server.sortOrder+1);
        if(server.pinned)nextPinnedOrder=qMax(nextPinnedOrder,server.pinnedOrder+1);
    }
    for(const auto& resolvedHop:dependencyResolution.servers){
        const auto definition=hopDefinitions.value(resolvedHop.id);
        QJsonObject settingsObject=definition.value(QStringLiteral("settings")).toObject();
        if(settingsObject.contains(QStringLiteral("dialerServerIds"))){
            const auto sourceDialerIds=settingsObject.value(QStringLiteral("dialerServerIds"));
            if(!sourceDialerIds.isArray()){lastError_=QStringLiteral("A Proxy Chain dependency has an invalid dial-through definition.");return false;}
            QJsonArray remappedDialerIds;
            QSet<QUuid> seenDialerIds;
            for(const auto& value:sourceDialerIds.toArray()){
                const QUuid sourceId(value.toString());
                const QUuid mapped=mappedIds.value(sourceId);
                if(!value.isString()||sourceId.isNull()||seenDialerIds.contains(sourceId)||mapped.isNull()){
                    lastError_=QStringLiteral("A Proxy Chain dependency has a missing, invalid, or duplicate dial-through Hop.");return false;
                }
                seenDialerIds.insert(sourceId);remappedDialerIds.append(mapped.toString(QUuid::WithoutBraces));
            }
            settingsObject.insert(QStringLiteral("dialerServerIds"),remappedDialerIds);
        }
        const QString protocol=definition.value(QStringLiteral("protocol")).toString().toLower();
        const QString address=definition.value(QStringLiteral("address")).toString();
        const quint16 port=static_cast<quint16>(definition.value(QStringLiteral("port")).toInt());
        auto match=std::find_if(existingServers.cbegin(),existingServers.cend(),[&](const Server& candidate){
            if(!candidate.enabled||mappedTargetIds.contains(candidate.id)||candidate.protocol.compare(protocol,Qt::CaseInsensitive)!=0||candidate.address!=address||candidate.port!=port)return false;
            QJsonParseError existingSettingsError;
            const auto existingSettings=QJsonDocument::fromJson(candidate.settingsJson.toUtf8(),&existingSettingsError);
            return existingSettingsError.error==QJsonParseError::NoError&&existingSettings.isObject()&&existingSettings.object()==settingsObject;
        });
        if(match!=existingServers.cend()){mappedIds.insert(resolvedHop.id,match->id);mappedTargetIds.insert(match->id);continue;}
        Server dependency;dependency.profileId=profileId;dependency.name=definition.value(QStringLiteral("name")).toString().trimmed();
        const QString baseName=dependency.name;int suffix=1;
        while(usedNames.contains(dependency.name.toCaseFolded()))dependency.name=QStringLiteral("%1 (Imported %2)").arg(baseName).arg(suffix++);
        usedNames.insert(dependency.name.toCaseFolded());
        dependency.protocol=protocol;dependency.address=address;dependency.port=port;
        dependency.settingsJson=QString::fromUtf8(QJsonDocument(settingsObject).toJson(QJsonDocument::Compact));
        dependency.enabled=true;dependency.sortOrder=nextOrder++;
        if(!saveServer(dependency)){lastError_=QStringLiteral("Cannot import Chain dependency '%1': %2").arg(dependency.name,lastError_);return false;}
        mappedIds.insert(resolvedHop.id,dependency.id);mappedTargetIds.insert(dependency.id);
    }
    QJsonArray remappedIds;
    for(const auto& value:sourceIds){
        const QUuid mapped=mappedIds.value(QUuid(value.toString()));
        if(mapped.isNull()){lastError_=QStringLiteral("A Proxy Chain ordered Hop could not be resolved.");return false;}
        remappedIds.append(mapped.toString(QUuid::WithoutBraces));
    }
    QJsonObject settings=originalSettings;settings.insert(QStringLiteral("serverIds"),remappedIds);
    QString chainName=requestedName;const QString baseChainName=requestedName;int chainSuffix=1;
    while(usedNames.contains(chainName.toCaseFolded()))chainName=QStringLiteral("%1 (Imported %2)").arg(baseChainName).arg(chainSuffix++);
    Server chain;chain.profileId=profileId;chain.name=chainName;chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
    chain.settingsJson=QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
    chain.enabled=true;chain.sortOrder=nextOrder;chain.pinned=chainObject.value(QStringLiteral("pinned")).toBool();if(chain.pinned)chain.pinnedOrder=nextPinnedOrder;
    if(!saveServer(chain)){lastError_=QStringLiteral("Cannot import Proxy Chain: %1").arg(lastError_);return false;}
    if(!database_.commit()){lastError_=database_.lastError().text();database_.rollback();return false;}
    transaction.committed=true;if(importedChainId)*importedChainId=chain.id;lastError_.clear();return true;
}

QJsonDocument ProfileRepository::exportProfile(const QUuid& profileId) const {
    lastError_.clear();
    if(!database_.isOpen()||profileId.isNull()){lastError_=QStringLiteral("An open database and Profile ID are required.");return {};}
    const auto allProfiles=profiles();
    if(!lastError_.isEmpty())return {};
    const auto profile=std::find_if(allProfiles.cbegin(),allProfiles.cend(),[&](const Profile& item){return item.id==profileId;});
    if(profile==allProfiles.cend()){lastError_=QStringLiteral("Profile was not found.");return {};}
    const auto allServers=servers(profileId);
    if(!lastError_.isEmpty())return {};
    QList<Server> structuralServers=allServers;
    for(auto& server:structuralServers)server.enabled=true;
    for(const auto& server:structuralServers){
        const auto resolution=resolveChainServers(structuralServers,server);
        if(!resolution.ok()){
            lastError_=QStringLiteral("Server '%1' has an invalid dependency definition: %2").arg(server.name,resolution.error);return {};
        }
    }
    for(const auto& server:allServers){
        if(!server.enabled)continue;
        const auto resolution=resolveChainServers(allServers,server);
        if(!resolution.ok()){
            lastError_=QStringLiteral("Server '%1' has an invalid dependency route: %2").arg(server.name,resolution.error);return {};
        }
    }
    QHash<QUuid,const Server*> serverById;
    for(const auto& server:allServers){
        if(server.id.isNull()||server.name.trimmed().isEmpty()||server.protocol.trimmed().isEmpty()||server.address.trimmed().isEmpty()||server.port==0){
            lastError_=QStringLiteral("Profile contains a Server with missing identity or endpoint data.");return {};
        }
        serverById.insert(server.id,&server);
    }
    QJsonArray exportedServers;
    for(const auto& server:allServers){
        QJsonObject settings;
        if(!server.settingsJson.trimmed().isEmpty()){
            QJsonParseError parseError;
            const auto document=QJsonDocument::fromJson(server.settingsJson.toUtf8(),&parseError);
            if(parseError.error!=QJsonParseError::NoError||!document.isObject()){
                lastError_=QStringLiteral("Server '%1' has malformed settings JSON.").arg(server.name);return {};
            }
            settings=document.object();
        }
        if(server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){
            const auto ids=settings.value(QStringLiteral("serverIds")).toArray();
            if(ids.size()<2){lastError_=QStringLiteral("Proxy Chain '%1' has fewer than two Hops.").arg(server.name);return {};}
            QSet<QUuid> seen;
            for(const auto& value:ids){
                const QUuid hopId(value.toString());
                if(!value.isString()||hopId.isNull()||seen.contains(hopId)){
                    lastError_=QStringLiteral("Proxy Chain '%1' contains an invalid or duplicate Hop.").arg(server.name);return {};
                }
                seen.insert(hopId);
                const Server* hop=serverById.value(hopId,nullptr);
                if(!hop||hop->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0||(server.enabled&&!hop->enabled)){
                    lastError_=QStringLiteral("Proxy Chain '%1' has a missing, nested, or disabled Hop.").arg(server.name);return {};
                }
            }
        }
        exportedServers.append(QJsonObject{
            {QStringLiteral("sourceId"),server.id.toString(QUuid::WithoutBraces)},
            {QStringLiteral("name"),server.name},
            {QStringLiteral("protocol"),server.protocol},
            {QStringLiteral("address"),server.address},
            {QStringLiteral("port"),static_cast<int>(server.port)},
            {QStringLiteral("settings"),settings},
            {QStringLiteral("enabled"),server.enabled},
            {QStringLiteral("pinned"),server.pinned},
            {QStringLiteral("pinnedOrder"),server.pinnedOrder},
            {QStringLiteral("sortOrder"),server.sortOrder}
        });
    }
    lastError_.clear();
    return QJsonDocument(QJsonObject{
        {QStringLiteral("format"),QStringLiteral("coredeck.profile")},
        {QStringLiteral("version"),1},
        {QStringLiteral("profile"),QJsonObject{
            {QStringLiteral("name"),profile->name},
            {QStringLiteral("dnsJson"),profile->dnsJson},
            {QStringLiteral("routingRulesJson"),profile->routingRulesJson}
        }},
        {QStringLiteral("servers"),exportedServers},
        {QStringLiteral("subscriptionsIncluded"),false},
        {QStringLiteral("subscriptionServersImportedAsManual"),true}
    });
}

bool ProfileRepository::importProfile(const QJsonDocument& archive,Profile* importedProfile) {
    lastError_.clear();
    if(importedProfile){importedProfile->id={};importedProfile->name.clear();}
    if(!database_.isOpen()||!archive.isObject()){
        lastError_=QStringLiteral("Import requires an open database and a Profile archive object.");return false;
    }
    const auto root=archive.object();
    if(root.value(QStringLiteral("format")).toString()!=QStringLiteral("coredeck.profile")||root.value(QStringLiteral("version")).toInt()!=1){
        lastError_=QStringLiteral("Unsupported Profile archive format or version.");return false;
    }
    if(!root.value(QStringLiteral("profile")).isObject()||!root.value(QStringLiteral("servers")).isArray()){
        lastError_=QStringLiteral("Profile archive is missing its Profile object or Servers array.");return false;
    }
    const QJsonObject archivedProfile=root.value(QStringLiteral("profile")).toObject();
    const QString requestedName=archivedProfile.value(QStringLiteral("name")).toString().trimmed();
    const QString dnsJson=archivedProfile.value(QStringLiteral("dnsJson")).toString();
    const QString routingRulesJson=archivedProfile.value(QStringLiteral("routingRulesJson")).toString();
    const auto validateProfileJson=[](const QString& value,bool expectObject,const QString& label)->QString{
        if(value.isEmpty())return {};
        QJsonParseError error;
        const QJsonDocument document=QJsonDocument::fromJson(value.toUtf8(),&error);
        if(error.error!=QJsonParseError::NoError||
           (expectObject?!document.isObject():!(document.isArray()||document.isObject())))
            return QStringLiteral("Profile archive contains invalid %1 JSON.").arg(label);
        return {};
    };
    if(const QString error=validateProfileJson(dnsJson,true,QStringLiteral("DNS"));!error.isEmpty()){
        lastError_=error;return false;
    }
    if(const QString error=validateProfileJson(routingRulesJson,false,QStringLiteral("routing"));!error.isEmpty()){
        lastError_=error;return false;
    }
    const auto serverArray=root.value(QStringLiteral("servers")).toArray();
    if(requestedName.isEmpty()){
        lastError_=QStringLiteral("Profile archive does not contain a valid Profile name.");return false;
    }
    struct ServerDefinition {
        QUuid sourceId;
        QString name;
        QString protocol;
        QString address;
        quint16 port{0};
        int sortOrder{0};
        int pinnedOrder{0};
        QJsonObject settings;
        bool enabled{true};
        bool pinned{false};
    };
    QList<ServerDefinition> definitions;
    QHash<QUuid,int> definitionIndex;
    for(const auto& value:serverArray){
        if(!value.isObject()){lastError_=QStringLiteral("Profile archive contains a malformed Server entry.");return false;}
        const auto object=value.toObject();
        ServerDefinition definition;
        definition.sourceId=QUuid(object.value(QStringLiteral("sourceId")).toString());
        definition.name=object.value(QStringLiteral("name")).toString().trimmed();
        definition.protocol=object.value(QStringLiteral("protocol")).toString().trimmed().toLower();
        definition.address=object.value(QStringLiteral("address")).toString().trimmed();
        const int port=object.value(QStringLiteral("port")).toInt();
        if(definition.sourceId.isNull()||definitionIndex.contains(definition.sourceId)||definition.name.isEmpty()||definition.protocol.isEmpty()||definition.address.isEmpty()||port<1||port>65535||!object.value(QStringLiteral("settings")).isObject()){
            lastError_=QStringLiteral("Profile archive contains a Server with invalid identity, endpoint, or settings.");return false;
        }
        definition.port=static_cast<quint16>(port);
        definition.settings=object.value(QStringLiteral("settings")).toObject();
        if(object.contains(QStringLiteral("enabled"))&&!object.value(QStringLiteral("enabled")).isBool()){
            lastError_=QStringLiteral("Profile archive contains a Server with an invalid enabled flag.");return false;
        }
        if(object.contains(QStringLiteral("pinned"))&&!object.value(QStringLiteral("pinned")).isBool()){
            lastError_=QStringLiteral("Profile archive contains a Server with an invalid pinned flag.");return false;
        }
        definition.enabled=object.value(QStringLiteral("enabled")).toBool(true);
        definition.pinned=object.value(QStringLiteral("pinned")).toBool(false);
        definition.sortOrder=qMax(0,object.value(QStringLiteral("sortOrder")).toInt(static_cast<int>(definitions.size())));
        definition.pinnedOrder=qMax(0,object.value(QStringLiteral("pinnedOrder")).toInt(static_cast<int>(definitions.size())));
        definitionIndex.insert(definition.sourceId,definitions.size());
        definitions.append(definition);
    }
    for(const auto& definition:definitions){
        if(definition.protocol!=QStringLiteral("chain"))continue;
        const auto ids=definition.settings.value(QStringLiteral("serverIds")).toArray();
        if(ids.size()<2){lastError_=QStringLiteral("Proxy Chain '%1' must contain at least two Hops.").arg(definition.name);return false;}
        QSet<QUuid> seen;
        for(const auto& value:ids){
            const QUuid hopId(value.toString());
            if(!value.isString()||hopId.isNull()||seen.contains(hopId)||!definitionIndex.contains(hopId)){
                lastError_=QStringLiteral("Proxy Chain '%1' contains a missing, invalid, or duplicate Hop.").arg(definition.name);return false;
            }
            seen.insert(hopId);
            const auto& hop=definitions.at(definitionIndex.value(hopId));
            if(hop.protocol==QStringLiteral("chain")||(definition.enabled&&!hop.enabled)){
                lastError_=QStringLiteral("Proxy Chain '%1' contains a nested or disabled Hop.").arg(definition.name);return false;
            }
        }
    }
    const QUuid sourceProfileId=QUuid::createUuid();
    QList<Server> sourceServers;
    for(const auto& definition:definitions){
        Server source;
        source.id=definition.sourceId;source.profileId=sourceProfileId;source.name=definition.name;
        source.protocol=definition.protocol;source.address=definition.protocol==QStringLiteral("chain")?QStringLiteral("chain"):definition.address;
        source.port=definition.protocol==QStringLiteral("chain")?1:definition.port;
        source.settingsJson=QString::fromUtf8(QJsonDocument(definition.settings).toJson(QJsonDocument::Compact));
        source.enabled=definition.enabled;
        sourceServers.append(source);
    }
    QList<Server> structuralServers=sourceServers;
    for(auto& server:structuralServers)server.enabled=true;
    for(const auto& source:structuralServers){
        const auto resolution=resolveChainServers(structuralServers,source);
        if(!resolution.ok()){
            lastError_=QStringLiteral("Server '%1' has an invalid dependency definition: %2").arg(source.name,resolution.error);return false;
        }
    }
    for(const auto& source:sourceServers){
        if(!source.enabled)continue;
        const auto resolution=resolveChainServers(sourceServers,source);
        if(!resolution.ok()){
            lastError_=QStringLiteral("Server '%1' has an invalid dependency route: %2").arg(source.name,resolution.error);return false;
        }
    }
    QSet<QString> existingProfileNames;
    const auto existingProfiles=profiles();
    if(!lastError_.isEmpty())return false;
    for(const auto& item:existingProfiles)existingProfileNames.insert(item.name.toCaseFolded());
    QString profileName=requestedName;
    int profileSuffix=1;
    while(existingProfileNames.contains(profileName.toCaseFolded()))profileName=QStringLiteral("%1 (Imported %2)").arg(requestedName).arg(profileSuffix++);
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    struct TransactionRollback {QSqlDatabase& database;bool committed{false};~TransactionRollback(){if(!committed)database.rollback();}} transaction{database_};
    Profile createdProfile;createdProfile.name=profileName;
    createdProfile.dnsJson=dnsJson;
    createdProfile.routingRulesJson=routingRulesJson;
    if(!saveProfile(createdProfile))return false;
    QHash<QUuid,QUuid> mappedIds;
    for(const auto& definition:definitions)mappedIds.insert(definition.sourceId,QUuid::createUuid());
    QList<QUuid> orderedNonChainIds;
    QSet<QUuid> orderedIds;
    for(const auto& source:structuralServers){
        if(source.protocol==QStringLiteral("chain"))continue;
        const auto resolution=resolveChainServers(structuralServers,source);
        for(const auto& dependency:resolution.servers){
            if(dependency.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0||orderedIds.contains(dependency.id))continue;
            orderedIds.insert(dependency.id);orderedNonChainIds.append(dependency.id);
        }
    }
    QList<ServerDefinition> importOrder;
    for(const auto& id:orderedNonChainIds)importOrder.append(definitions.at(definitionIndex.value(id)));
    for(const auto& definition:definitions)if(definition.protocol==QStringLiteral("chain"))importOrder.append(definition);
    QSet<QString> usedServerNames;
    for(const auto& definition:importOrder){
            const bool isChain=definition.protocol==QStringLiteral("chain");
            Server server;
            server.id=mappedIds.value(definition.sourceId);
            server.profileId=createdProfile.id;
            server.name=definition.name;
            const QString baseName=definition.name;
            int suffix=1;
            while(usedServerNames.contains(server.name.toCaseFolded()))server.name=QStringLiteral("%1 (Imported %2)").arg(baseName).arg(suffix++);
            usedServerNames.insert(server.name.toCaseFolded());
            server.protocol=definition.protocol;
            server.address=isChain?QStringLiteral("chain"):definition.address;
            server.port=isChain?1:definition.port;
            QJsonObject settings=definition.settings;
            const auto remapDependencyIds=[&](const QJsonValue& sourceValue,const QString& dependencyLabel,QJsonArray* remapped)->bool{
                if(!sourceValue.isArray()){lastError_=QStringLiteral("%1 dependency list is not an array.").arg(dependencyLabel);return false;}
                QSet<QUuid> seen;
                for(const auto& value:sourceValue.toArray()){
                    const QUuid sourceId(value.toString());
                    const QUuid mapped=mappedIds.value(sourceId);
                    if(!value.isString()||sourceId.isNull()||seen.contains(sourceId)||mapped.isNull()){
                        lastError_=QStringLiteral("%1 contains a missing, invalid, or duplicate dependency.").arg(dependencyLabel);return false;
                    }
                    seen.insert(sourceId);
                    remapped->append(mapped.toString(QUuid::WithoutBraces));
                }
                return true;
            };
            if(isChain){
                QJsonArray remappedIds;
                if(!remapDependencyIds(settings.value(QStringLiteral("serverIds")),QStringLiteral("Proxy Chain Hop"),&remappedIds))return false;
                settings.insert(QStringLiteral("serverIds"),remappedIds);
            }
            if(settings.contains(QStringLiteral("dialerServerIds"))){
                QJsonArray remappedDialerIds;
                if(!remapDependencyIds(settings.value(QStringLiteral("dialerServerIds")),QStringLiteral("Dial-through Hop"),&remappedDialerIds))return false;
                settings.insert(QStringLiteral("dialerServerIds"),remappedDialerIds);
            }
            server.settingsJson=QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
            server.enabled=definition.enabled;
            server.pinned=definition.pinned;
            server.sortOrder=definition.sortOrder;
            server.pinnedOrder=server.pinned?definition.pinnedOrder:0;
            if(!saveServer(server)){
                lastError_=QStringLiteral("Cannot import Server '%1': %2").arg(server.name,lastError_);return false;
            }
    }
    if(!database_.commit()){lastError_=database_.lastError().text();return false;}
    transaction.committed=true;
    lastError_.clear();
    if(importedProfile)*importedProfile=createdProfile;
    return true;
}

} // namespace coredeck
