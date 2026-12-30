#include "infrastructure/instance_repository.h"
#include "domain/dns_policy.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QSet>
#include <QVariant>
#include <QFileInfo>
namespace coredeck {
namespace {
InstanceState stateFromInt(int v){if(v<0||v>static_cast<int>(InstanceState::Failed))return InstanceState::Stopped;return static_cast<InstanceState>(v);}
Instance readInstance(const QSqlQuery& q){Instance x;x.id=QUuid(q.value(0).toString());x.name=q.value(1).toString();const int core=q.value(2).toInt();x.coreType=core>=0&&core<=static_cast<int>(CoreType::Concord)?static_cast<CoreType>(core):CoreType::Xray;x.socksPort=static_cast<quint16>(q.value(3).toUInt());x.httpPort=static_cast<quint16>(q.value(4).toUInt());x.state=stateFromInt(q.value(5).toInt());x.profileId=QUuid(q.value(6).toString());x.serverId=QUuid(q.value(7).toString());const auto chain=QJsonDocument::fromJson(q.value(8).toString().toUtf8()).array();for(const auto& item:chain)if(item.isString()){const QUuid chainId(item.toString());if(!chainId.isNull())x.chainServerIds.append(chainId);}x.autoStart=q.value(9).toBool();x.dnsJson=q.value(10).toString();x.routingRulesJson=q.value(11).toString();x.optionsJson=q.value(12).toString();x.rawConfig=q.value(13).toString();const int storedLogLevel=q.value(14).toInt();x.logLevel=storedLogLevel>=0&&storedLogLevel<=static_cast<int>(LogLevel::Error)?static_cast<LogLevel>(storedLogLevel):LogLevel::Info;x.warpEnabled=q.value(15).toBool();if(x.dnsJson.isEmpty())x.dnsJson=QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})");if(x.routingRulesJson.isEmpty())x.routingRulesJson=QStringLiteral("[]");return x;}
constexpr auto columns="id,name,core_type,socks_port,http_port,state,profile_id,server_id,chain_json,auto_start,dns_json,routing_rules_json,options_json,raw_config,log_level,warp_enabled";
}
InstanceRepository::InstanceRepository(const QString& path):connectionName_(QUuid::createUuid().toString(QUuid::WithoutBraces)){database_=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connectionName_);database_.setDatabaseName(path);if(!database_.open()){lastError_=database_.lastError().text();return;}initializeSchema();}
InstanceRepository::InstanceRepository(const QSqlDatabase& sharedDatabase):database_(sharedDatabase),ownsConnection_(false){if(!database_.isOpen()){lastError_=QStringLiteral("Shared database connection is not open.");return;}initializeSchema();}
InstanceRepository::~InstanceRepository(){if(ownsConnection_){if(database_.isValid())database_.close();database_=QSqlDatabase();QSqlDatabase::removeDatabase(connectionName_);}}
bool InstanceRepository::isOpen()const noexcept{return database_.isOpen();}
QString InstanceRepository::lastError()const{return lastError_;}
int InstanceRepository::schemaVersion()const{QSqlQuery q(database_);if(!q.exec(QStringLiteral("SELECT COALESCE(MAX(version),0) FROM instance_schema_migrations"))||!q.next())return 0;return q.value(0).toInt();}
bool InstanceRepository::initializeSchema(){
    if(!database_.transaction()){lastError_=database_.lastError().text();return false;}
    struct TransactionRollback {QSqlDatabase& database;bool committed{false};~TransactionRollback(){if(!committed)database.rollback();}};
    TransactionRollback transaction{database_};
    QSqlQuery q(database_);const QStringList statements{
        QStringLiteral("CREATE TABLE IF NOT EXISTS instances (id TEXT PRIMARY KEY NOT NULL,name TEXT NOT NULL COLLATE NOCASE UNIQUE,core_type INTEGER NOT NULL DEFAULT 0,socks_port INTEGER NOT NULL,http_port INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 0,profile_id TEXT NULL,server_id TEXT NULL,chain_json TEXT NOT NULL DEFAULT '[]',auto_start INTEGER NOT NULL DEFAULT 0,raw_config TEXT DEFAULT '',log_level INTEGER NOT NULL DEFAULT 1,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,CHECK(socks_port BETWEEN 1 AND 45535),CHECK(http_port BETWEEN 1 AND 65535),CHECK(socks_port <> http_port),CHECK(socks_port+20000 <> http_port))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS instance_schema_migrations (version INTEGER PRIMARY KEY NOT NULL,name TEXT NOT NULL,applied_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS app_settings (key TEXT PRIMARY KEY NOT NULL,value TEXT NOT NULL)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_instances_socks_port ON instances(socks_port)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_instances_http_port ON instances(http_port)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_instances_api_port ON instances(socks_port+20000)"),
        QStringLiteral("DROP TRIGGER IF EXISTS trg_instance_ports_insert"),
        QStringLiteral("CREATE TRIGGER trg_instance_ports_insert BEFORE INSERT ON instances WHEN NEW.socks_port+20000=NEW.http_port OR NEW.socks_port IN (SELECT socks_port FROM instances WHERE id<>NEW.id UNION SELECT http_port FROM instances WHERE id<>NEW.id) OR NEW.http_port IN (SELECT socks_port FROM instances WHERE id<>NEW.id UNION SELECT http_port FROM instances WHERE id<>NEW.id) BEGIN SELECT RAISE(ABORT,'Instance ports overlap'); END"),
        QStringLiteral("DROP TRIGGER IF EXISTS trg_instance_ports_update"),
        QStringLiteral("CREATE TRIGGER trg_instance_ports_update BEFORE UPDATE OF socks_port,http_port ON instances WHEN (NEW.socks_port<>OLD.socks_port OR NEW.http_port<>OLD.http_port) AND (NEW.socks_port+20000=NEW.http_port OR NEW.socks_port IN (SELECT socks_port FROM instances WHERE id<>OLD.id UNION SELECT http_port FROM instances WHERE id<>OLD.id) OR NEW.http_port IN (SELECT socks_port FROM instances WHERE id<>OLD.id UNION SELECT http_port FROM instances WHERE id<>OLD.id)) BEGIN SELECT RAISE(ABORT,'Instance ports overlap'); END"),
        QStringLiteral("DROP TRIGGER IF EXISTS trg_instance_api_ports_insert"),
        QStringLiteral("CREATE TRIGGER trg_instance_api_ports_insert BEFORE INSERT ON instances WHEN NEW.socks_port>45535 OR NEW.socks_port+20000=NEW.http_port OR NEW.socks_port+20000 IN (SELECT socks_port FROM instances WHERE id<>NEW.id UNION SELECT http_port FROM instances WHERE id<>NEW.id) OR NEW.socks_port IN (SELECT socks_port+20000 FROM instances WHERE id<>NEW.id) OR NEW.http_port IN (SELECT socks_port+20000 FROM instances WHERE id<>NEW.id) BEGIN SELECT RAISE(ABORT,'Instance API port overlaps'); END"),
        QStringLiteral("DROP TRIGGER IF EXISTS trg_instance_api_ports_update"),
        QStringLiteral("CREATE TRIGGER trg_instance_api_ports_update BEFORE UPDATE OF socks_port,http_port ON instances WHEN (NEW.socks_port<>OLD.socks_port OR NEW.http_port<>OLD.http_port) AND (NEW.socks_port>45535 OR NEW.socks_port+20000=NEW.http_port OR NEW.socks_port+20000 IN (SELECT socks_port FROM instances WHERE id<>OLD.id UNION SELECT http_port FROM instances WHERE id<>OLD.id) OR NEW.socks_port IN (SELECT socks_port+20000 FROM instances WHERE id<>OLD.id) OR NEW.http_port IN (SELECT socks_port+20000 FROM instances WHERE id<>OLD.id)) BEGIN SELECT RAISE(ABORT,'Instance API port overlaps'); END")
    };
    for(const auto& s:statements)if(!q.exec(s)){lastError_=q.lastError().text();return false;}
    QSet<QString> columnsFound;if(!q.exec(QStringLiteral("PRAGMA table_info(instances)"))){lastError_=q.lastError().text();return false;}while(q.next())columnsFound.insert(q.value(1).toString());
    if(!columnsFound.contains(QStringLiteral("profile_id"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN profile_id TEXT NULL"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("server_id"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN server_id TEXT NULL"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("chain_json"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN chain_json TEXT NOT NULL DEFAULT '[]'"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("auto_start"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN auto_start INTEGER NOT NULL DEFAULT 0"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("options_json"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN options_json TEXT NOT NULL DEFAULT '{}'"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("dns_json"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN dns_json TEXT NOT NULL DEFAULT '{\"servers\":[\"1.1.1.1\",\"8.8.8.8\"]}'"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("routing_rules_json"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN routing_rules_json TEXT NOT NULL DEFAULT '[]'"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("raw_config"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN raw_config TEXT DEFAULT ''"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("log_level"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN log_level INTEGER NOT NULL DEFAULT 1"))){lastError_=q.lastError().text();return false;}
    if(!columnsFound.contains(QStringLiteral("warp_enabled"))&&!q.exec(QStringLiteral("ALTER TABLE instances ADD COLUMN warp_enabled INTEGER NOT NULL DEFAULT 0"))){lastError_=q.lastError().text();return false;}
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO instance_schema_migrations(version,name) VALUES(1,:name)"));
    q.bindValue(QStringLiteral(":name"),QStringLiteral("instance_storage_and_runtime_settings"));
    if(!q.exec()){lastError_=q.lastError().text();return false;}
    q.finish();

    // Migration 5: Remove the 1:1 Profile-Instance restriction (allow multiple Instances per Profile)
    // Drop the unique index if it exists from a previous migration
    if(!q.exec(QStringLiteral("DROP INDEX IF EXISTS idx_instances_profile_unique"))){lastError_=q.lastError().text();return false;}
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO instance_schema_migrations(version,name) VALUES(5,:name)"));
    q.bindValue(QStringLiteral(":name"),QStringLiteral("multiple_instances_per_profile"));
    if(!q.exec()){lastError_=q.lastError().text();return false;}
    q.finish();

    // Migration 6: Persist the per-Instance core log verbosity.
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO instance_schema_migrations(version,name) VALUES(6,:name)"));
    q.bindValue(QStringLiteral(":name"),QStringLiteral("persist_instance_log_level"));
    if(!q.exec()){lastError_=q.lastError().text();return false;}
    q.finish();

    // Migration 7: Per-Instance Cloudflare WARP routing; existing Instances stay direct.
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO instance_schema_migrations(version,name) VALUES(7,:name)"));
    q.bindValue(QStringLiteral(":name"),QStringLiteral("per_instance_warp_routing"));
    if(!q.exec()){lastError_=q.lastError().text();return false;}
    q.finish();

    if(!database_.commit()){lastError_=database_.lastError().text();return false;}
    transaction.committed=true;
    return true;
}
QList<Instance> InstanceRepository::all()const{QList<Instance> out;if(!database_.isOpen())return out;QSqlQuery q(database_);if(!q.exec(QStringLiteral("SELECT ")+QString::fromLatin1(columns)+QStringLiteral(" FROM instances ORDER BY name COLLATE NOCASE"))){lastError_=q.lastError().text();return out;}while(q.next())out.append(readInstance(q));return out;}
std::optional<Instance> InstanceRepository::find(const QUuid& id)const{QSqlQuery q(database_);q.prepare(QStringLiteral("SELECT ")+QString::fromLatin1(columns)+QStringLiteral(" FROM instances WHERE id=:id"));q.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));if(!q.exec()){lastError_=q.lastError().text();return std::nullopt;}if(!q.next())return std::nullopt;return readInstance(q);}
bool InstanceRepository::backupTo(const QString& destinationPath){if(!database_.isOpen()||destinationPath.trimmed().isEmpty()||QFileInfo::exists(destinationPath)){lastError_=QStringLiteral("Backup destination is invalid or already exists.");return false;}QSqlQuery q(database_);q.prepare(QStringLiteral("VACUUM INTO :destination"));q.bindValue(QStringLiteral(":destination"),QFileInfo(destinationPath).absoluteFilePath());if(!q.exec()){lastError_=q.lastError().text();return false;}return true;}
QString InstanceRepository::setting(const QString& key)const{QSqlQuery q(database_);q.prepare(QStringLiteral("SELECT value FROM app_settings WHERE key=:key"));q.bindValue(QStringLiteral(":key"),key);if(!q.exec()){lastError_=q.lastError().text();return {};}return q.next()?q.value(0).toString():QString();}
bool InstanceRepository::setSetting(const QString& key,const QString& value){QSqlQuery q(database_);q.prepare(QStringLiteral("INSERT INTO app_settings(key,value) VALUES(:key,:value) ON CONFLICT(key) DO UPDATE SET value=excluded.value"));q.bindValue(QStringLiteral(":key"),key);q.bindValue(QStringLiteral(":value"),value);if(!q.exec()){lastError_=q.lastError().text();return false;}return true;}
bool InstanceRepository::resetTransientStates(){QSqlQuery q(database_);if(!q.exec(QStringLiteral("UPDATE instances SET state=0 WHERE state IN (1,2,3)"))){lastError_=q.lastError().text();return false;}return true;}
bool InstanceRepository::save(const Instance& x){
    if (x.coreType == CoreType::Tor) {
        lastError_ = QStringLiteral("Tor is a standalone service and must be saved through TorServiceRepository.");
        return false;
    }
    if(!database_.isOpen()||!x.hasValidIdentity()||x.socksPort==0||x.httpPort==0||x.socksPort==x.httpPort||x.socksPort>45535||static_cast<quint32>(x.socksPort)+20000==x.httpPort){lastError_=QStringLiteral("Invalid Instance identity or ports.");return false;}
    const DnsPolicyResult dnsPolicy = DnsPolicy::build(x.dnsJson);
    if (!dnsPolicy.ok) {
        lastError_ = QStringLiteral("Invalid Instance DNS policy: %1").arg(dnsPolicy.error);
        return false;
    }
    if (x.coreType == CoreType::Xray && !dnsPolicy.xrayError.isEmpty()) {
        lastError_ = QStringLiteral("DNS policy is not supported by Xray: %1").arg(dnsPolicy.xrayError);
        return false;
    }
    if (x.coreType == CoreType::SingBox && !dnsPolicy.singBoxError.isEmpty()) {
        lastError_ = QStringLiteral("DNS policy is not supported by sing-box: %1").arg(dnsPolicy.singBoxError);
        return false;
    }
    // When the Profile/Server tables are present (the normal application database),
    // validate references here as well as enforcing the unique Profile index in SQLite.
    // Standalone legacy InstanceRepository databases remain readable for migration tools.
    QSqlQuery schema(database_);
    if(!schema.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='profiles'"))){lastError_=schema.lastError().text();return false;}
    const bool hasProfileSchema=schema.next();
    if(hasProfileSchema){
        if(x.profileId.isNull()&&!x.serverId.isNull()){
            lastError_=QStringLiteral("An Instance cannot select a Server without a Profile.");return false;
        }
        if(!x.profileId.isNull()){
            QSqlQuery profile(database_);profile.prepare(QStringLiteral("SELECT 1 FROM profiles WHERE id=:id"));
            profile.bindValue(QStringLiteral(":id"),x.profileId.toString(QUuid::WithoutBraces));
            if(!profile.exec()){lastError_=profile.lastError().text();return false;}
            if(!profile.next()){lastError_=QStringLiteral("The selected Profile does not exist.");return false;}
            if(!x.serverId.isNull()){
                QSqlQuery server(database_);server.prepare(QStringLiteral("SELECT enabled FROM servers WHERE id=:id AND profile_id=:profile"));
                server.bindValue(QStringLiteral(":id"),x.serverId.toString(QUuid::WithoutBraces));
                server.bindValue(QStringLiteral(":profile"),x.profileId.toString(QUuid::WithoutBraces));
                if(!server.exec()){lastError_=server.lastError().text();return false;}
                if(!server.next()){lastError_=QStringLiteral("The selected Server does not belong to the Instance Profile.");return false;}
                if(!server.value(0).toBool()){lastError_=QStringLiteral("The selected Server is disabled and cannot be assigned to an Instance.");return false;}
            }
        }
    }
    QJsonArray chain;for(const auto& id:x.chainServerIds)if(!id.isNull())chain.append(id.toString(QUuid::WithoutBraces));
    QSqlQuery q(database_);q.prepare(QStringLiteral("INSERT INTO instances(id,name,core_type,socks_port,http_port,state,profile_id,server_id,chain_json,auto_start,dns_json,routing_rules_json,options_json,raw_config,log_level,warp_enabled) VALUES(:id,:name,:core,:socks,:http,:state,:profile,:server,:chain,:auto_start,:dns,:routing,:options,:raw,:log_level,:warp_enabled) ON CONFLICT(id) DO UPDATE SET name=excluded.name,core_type=excluded.core_type,socks_port=excluded.socks_port,http_port=excluded.http_port,state=excluded.state,profile_id=excluded.profile_id,server_id=excluded.server_id,chain_json=excluded.chain_json,auto_start=excluded.auto_start,dns_json=excluded.dns_json,routing_rules_json=excluded.routing_rules_json,options_json=excluded.options_json,raw_config=excluded.raw_config,log_level=excluded.log_level,warp_enabled=excluded.warp_enabled,updated_at=CURRENT_TIMESTAMP"));
    q.bindValue(QStringLiteral(":id"),x.id.toString(QUuid::WithoutBraces));q.bindValue(QStringLiteral(":name"),x.name.trimmed());q.bindValue(QStringLiteral(":core"),static_cast<int>(x.coreType));q.bindValue(QStringLiteral(":socks"),x.socksPort);q.bindValue(QStringLiteral(":http"),x.httpPort);q.bindValue(QStringLiteral(":state"),static_cast<int>(x.state));
    q.bindValue(QStringLiteral(":profile"),x.profileId.isNull()?QVariant():QVariant(x.profileId.toString(QUuid::WithoutBraces)));q.bindValue(QStringLiteral(":server"),x.serverId.isNull()?QVariant():QVariant(x.serverId.toString(QUuid::WithoutBraces)));
    q.bindValue(QStringLiteral(":chain"),QString::fromUtf8(QJsonDocument(chain).toJson(QJsonDocument::Compact)));q.bindValue(QStringLiteral(":auto_start"),x.autoStart?1:0);q.bindValue(QStringLiteral(":dns"),x.dnsJson.isEmpty()?QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})"):x.dnsJson);q.bindValue(QStringLiteral(":options"),x.optionsJson.isEmpty()?QStringLiteral("{}"):x.optionsJson);q.bindValue(QStringLiteral(":routing"),x.routingRulesJson.isEmpty()?QStringLiteral("[]"):x.routingRulesJson);
    const QString rawConfigValue = x.rawConfig.isNull() ? QString() : x.rawConfig;
    q.bindValue(QStringLiteral(":raw"), QVariant(rawConfigValue));
    const int logLevel = static_cast<int>(x.logLevel);
    if (logLevel < static_cast<int>(LogLevel::Debug) || logLevel > static_cast<int>(LogLevel::Error)) {
        lastError_ = QStringLiteral("Invalid Instance log level.");
        return false;
    }
    q.bindValue(QStringLiteral(":log_level"), logLevel);
    q.bindValue(QStringLiteral(":warp_enabled"), x.warpEnabled ? 1 : 0);
    if(!q.exec()){lastError_=q.lastError().text();return false;}return true;
}
bool InstanceRepository::remove(const QUuid& id){QSqlQuery q(database_);q.prepare(QStringLiteral("DELETE FROM instances WHERE id=:id"));q.bindValue(QStringLiteral(":id"),id.toString(QUuid::WithoutBraces));if(!q.exec()){lastError_=q.lastError().text();return false;}if(q.numRowsAffected()==0){lastError_=QStringLiteral("Instance was not found.");return false;}return true;}
} // namespace coredeck
