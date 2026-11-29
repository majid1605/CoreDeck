#include "infrastructure/instance_repository.h"
#include <QSqlError>
#include <QSqlQuery>

namespace coredeck {
namespace {
InstanceState stateFromInt(int value) {
    if (value < static_cast<int>(InstanceState::Stopped) ||
        value > static_cast<int>(InstanceState::Failed)) return InstanceState::Stopped;
    return static_cast<InstanceState>(value);
}
Instance readInstance(const QSqlQuery& query) {
    Instance item;
    item.id = QUuid(query.value(0).toString());
    item.name = query.value(1).toString();
    const int core = query.value(2).toInt();
    item.coreType = core >= 0 && core <= static_cast<int>(CoreType::External)
        ? static_cast<CoreType>(core) : CoreType::Xray;
    item.socksPort = static_cast<quint16>(query.value(3).toUInt());
    item.httpPort = static_cast<quint16>(query.value(4).toUInt());
    item.state = stateFromInt(query.value(5).toInt());
    return item;
}
constexpr auto selectColumns = "id, name, core_type, socks_port, http_port, state";
}

InstanceRepository::InstanceRepository(const QString& databasePath)
    : connectionName_(QUuid::createUuid().toString(QUuid::WithoutBraces)) {
    database_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
    database_.setDatabaseName(databasePath);
    if (!database_.open()) { lastError_ = database_.lastError().text(); return; }
    initializeSchema();
}
InstanceRepository::~InstanceRepository() {
    if (database_.isValid()) database_.close();
    database_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName_);
}
bool InstanceRepository::isOpen() const noexcept { return database_.isOpen(); }
QString InstanceRepository::lastError() const { return lastError_; }

bool InstanceRepository::initializeSchema() {
    QSqlQuery query(database_);
    const QStringList statements{
        QStringLiteral("CREATE TABLE IF NOT EXISTS instances (id TEXT PRIMARY KEY NOT NULL,"
            "name TEXT NOT NULL COLLATE NOCASE UNIQUE,core_type INTEGER NOT NULL DEFAULT 0,"
            "socks_port INTEGER NOT NULL,http_port INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 0,"
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
            "CHECK(socks_port BETWEEN 1 AND 65535),CHECK(http_port BETWEEN 1 AND 65535),CHECK(socks_port <> http_port))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS app_settings (key TEXT PRIMARY KEY NOT NULL,value TEXT NOT NULL)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_instances_socks_port ON instances(socks_port)"),
        QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_instances_http_port ON instances(http_port)"),
        QStringLiteral("CREATE TRIGGER IF NOT EXISTS trg_instance_ports_insert BEFORE INSERT ON instances WHEN "
            "NEW.socks_port IN (SELECT socks_port FROM instances UNION SELECT http_port FROM instances) OR "
            "NEW.http_port IN (SELECT socks_port FROM instances UNION SELECT http_port FROM instances) "
            "BEGIN SELECT RAISE(ABORT, 'Instance ports overlap'); END"),
        QStringLiteral("CREATE TRIGGER IF NOT EXISTS trg_instance_ports_update BEFORE UPDATE OF socks_port,http_port ON instances WHEN "
            "NEW.socks_port IN (SELECT socks_port FROM instances WHERE id <> OLD.id UNION SELECT http_port FROM instances WHERE id <> OLD.id) OR "
            "NEW.http_port IN (SELECT socks_port FROM instances WHERE id <> OLD.id UNION SELECT http_port FROM instances WHERE id <> OLD.id) "
            "BEGIN SELECT RAISE(ABORT, 'Instance ports overlap'); END")
    };
    for (const auto& statement : statements) {
        if (!query.exec(statement)) { lastError_ = query.lastError().text(); return false; }
    }
    return true;
}
QList<Instance> InstanceRepository::all() const {
    QList<Instance> result;
    if (!database_.isOpen()) return result;
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral("SELECT ") + QString::fromLatin1(selectColumns) +
                    QStringLiteral(" FROM instances ORDER BY name COLLATE NOCASE"))) {
        lastError_ = query.lastError().text(); return result;
    }
    while (query.next()) result.append(readInstance(query));
    return result;
}
std::optional<Instance> InstanceRepository::find(const QUuid& id) const {
    if (!database_.isOpen()) return std::nullopt;
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("SELECT ") + QString::fromLatin1(selectColumns) +
                  QStringLiteral(" FROM instances WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id.toString(QUuid::WithoutBraces));
    if (!query.exec()) { lastError_ = query.lastError().text(); return std::nullopt; }
    if (!query.next()) return std::nullopt;
    return readInstance(query);
}
QString InstanceRepository::setting(const QString& key) const {
    if (!database_.isOpen()) return {};
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("SELECT value FROM app_settings WHERE key = :key"));
    query.bindValue(QStringLiteral(":key"), key);
    if (!query.exec()) { lastError_ = query.lastError().text(); return {}; }
    return query.next() ? query.value(0).toString() : QString();
}
bool InstanceRepository::setSetting(const QString& key, const QString& value) {
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("INSERT INTO app_settings(key,value) VALUES(:key,:value) "
        "ON CONFLICT(key) DO UPDATE SET value=excluded.value"));
    query.bindValue(QStringLiteral(":key"), key);
    query.bindValue(QStringLiteral(":value"), value);
    if (!query.exec()) { lastError_ = query.lastError().text(); return false; }
    return true;
}
bool InstanceRepository::resetTransientStates() {
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral("UPDATE instances SET state = 0 WHERE state IN (1,2,3)"))) {
        lastError_ = query.lastError().text(); return false;
    }
    return true;
}
bool InstanceRepository::save(const Instance& item) {
    if (!database_.isOpen()) { lastError_ = QStringLiteral("Database is not open."); return false; }
    if (!item.hasValidIdentity() || item.socksPort == 0 || item.httpPort == 0 ||
        item.socksPort == item.httpPort) {
        lastError_ = QStringLiteral("Invalid Instance identity or ports."); return false;
    }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("INSERT INTO instances (id,name,core_type,socks_port,http_port,state) "
        "VALUES (:id,:name,:core,:socks,:http,:state) ON CONFLICT(id) DO UPDATE SET "
        "name=excluded.name,core_type=excluded.core_type,socks_port=excluded.socks_port,"
        "http_port=excluded.http_port,state=excluded.state,updated_at=CURRENT_TIMESTAMP"));
    query.bindValue(QStringLiteral(":id"), item.id.toString(QUuid::WithoutBraces));
    query.bindValue(QStringLiteral(":name"), item.name.trimmed());
    query.bindValue(QStringLiteral(":core"), static_cast<int>(item.coreType));
    query.bindValue(QStringLiteral(":socks"), item.socksPort);
    query.bindValue(QStringLiteral(":http"), item.httpPort);
    query.bindValue(QStringLiteral(":state"), static_cast<int>(item.state));
    if (!query.exec()) { lastError_ = query.lastError().text(); return false; }
    return true;
}
bool InstanceRepository::remove(const QUuid& id) {
    if (!database_.isOpen()) { lastError_ = QStringLiteral("Database is not open."); return false; }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("DELETE FROM instances WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id.toString(QUuid::WithoutBraces));
    if (!query.exec()) { lastError_ = query.lastError().text(); return false; }
    if (query.numRowsAffected() == 0) { lastError_ = QStringLiteral("Instance was not found."); return false; }
    return true;
}
} // namespace coredeck
