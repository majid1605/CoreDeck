#include "infrastructure/instance_repository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace coredeck {
namespace {
QString stateToString(InstanceState state) {
    return QString::number(static_cast<int>(state));
}
InstanceState stateFromInt(int value) {
    if (value < static_cast<int>(InstanceState::Stopped) ||
        value > static_cast<int>(InstanceState::Failed))
        return InstanceState::Stopped;
    return static_cast<InstanceState>(value);
}
Instance readInstance(const QSqlQuery& query) {
    Instance item;
    item.id = QUuid(query.value(0).toString());
    item.name = query.value(1).toString();
    item.coreType = static_cast<CoreType>(query.value(2).toInt());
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
    if (!database_.open()) {
        lastError_ = database_.lastError().text();
        return;
    }
    initializeSchema();
}

InstanceRepository::~InstanceRepository() {
    if (database_.isValid()) database_.close();
    database_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName_);
}

bool InstanceRepository::isOpen() const noexcept {
    return database_.isOpen();
}

QString InstanceRepository::lastError() const {
    return lastError_;
}

bool InstanceRepository::initializeSchema() {
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS instances ("
        "id TEXT PRIMARY KEY NOT NULL,"
        "name TEXT NOT NULL COLLATE NOCASE UNIQUE,"
        "core_type INTEGER NOT NULL DEFAULT 0,"
        "socks_port INTEGER NOT NULL,"
        "http_port INTEGER NOT NULL,"
        "state INTEGER NOT NULL DEFAULT 0,"
        "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "CHECK(socks_port BETWEEN 1 AND 65535),"
        "CHECK(http_port BETWEEN 1 AND 65535),"
        "CHECK(socks_port <> http_port))"))) {
        lastError_ = query.lastError().text();
        return false;
    }
    if (!query.exec(QStringLiteral(
        "CREATE UNIQUE INDEX IF NOT EXISTS idx_instances_socks_port ON instances(socks_port)")) ||
        !query.exec(QStringLiteral(
        "CREATE UNIQUE INDEX IF NOT EXISTS idx_instances_http_port ON instances(http_port)"))) {
        lastError_ = query.lastError().text();
        return false;
    }
    return true;
}

QList<Instance> InstanceRepository::all() const {
    QList<Instance> result;
    if (!database_.isOpen()) return result;
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral("SELECT ") + QString::fromLatin1(selectColumns) +
                    QStringLiteral(" FROM instances ORDER BY name COLLATE NOCASE"))) {
        lastError_ = query.lastError().text();
        return result;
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
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next()) return std::nullopt;
    return readInstance(query);
}

bool InstanceRepository::save(const Instance& item) {
    if (!database_.isOpen()) {
        lastError_ = QStringLiteral("Database is not open.");
        return false;
    }
    if (!item.hasValidIdentity() || item.socksPort == 0 || item.httpPort == 0 ||
        item.socksPort == item.httpPort) {
        lastError_ = QStringLiteral("Invalid Instance identity or ports.");
        return false;
    }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "INSERT INTO instances (id,name,core_type,socks_port,http_port,state) "
        "VALUES (:id,:name,:core,:socks,:http,:state) "
        "ON CONFLICT(id) DO UPDATE SET name=excluded.name, core_type=excluded.core_type, "
        "socks_port=excluded.socks_port, http_port=excluded.http_port, "
        "state=excluded.state, updated_at=CURRENT_TIMESTAMP"));
    query.bindValue(QStringLiteral(":id"), item.id.toString(QUuid::WithoutBraces));
    query.bindValue(QStringLiteral(":name"), item.name.trimmed());
    query.bindValue(QStringLiteral(":core"), static_cast<int>(item.coreType));
    query.bindValue(QStringLiteral(":socks"), item.socksPort);
    query.bindValue(QStringLiteral(":http"), item.httpPort);
    query.bindValue(QStringLiteral(":state"), stateToString(item.state).toInt());
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        return false;
    }
    return true;
}

bool InstanceRepository::remove(const QUuid& id) {
    if (!database_.isOpen()) {
        lastError_ = QStringLiteral("Database is not open.");
        return false;
    }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("DELETE FROM instances WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id.toString(QUuid::WithoutBraces));
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() == 0) {
        lastError_ = QStringLiteral("Instance was not found.");
        return false;
    }
    return true;
}

} // namespace coredeck
