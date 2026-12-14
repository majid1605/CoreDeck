#include "infrastructure/tor_service_repository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace coredeck {

TorServiceRepository::TorServiceRepository(const QSqlDatabase& database)
    : database_(database) {
    if (!database_.isOpen()) {
        lastError_ = QStringLiteral("Shared database connection is not open.");
        return;
    }
    initializeSchema();
}

bool TorServiceRepository::isOpen() const noexcept { return database_.isOpen(); }
QString TorServiceRepository::lastError() const { return lastError_; }

bool TorServiceRepository::initializeSchema() {
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS tor_service ("
        "singleton INTEGER PRIMARY KEY NOT NULL CHECK(singleton=1),"
        "id TEXT NOT NULL UNIQUE,"
        "socks_port INTEGER NOT NULL,"
        "http_port INTEGER NOT NULL,"
        "auto_start INTEGER NOT NULL DEFAULT 0,"
        "options_json TEXT NOT NULL DEFAULT '{}',"
        "updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "CHECK(socks_port BETWEEN 1 AND 45535),"
        "CHECK(http_port BETWEEN 1 AND 65535),"
        "CHECK(socks_port<>http_port),"
        "CHECK(socks_port+20000<>http_port))"))) {
        lastError_ = query.lastError().text();
        return false;
    }
    return true;
}

std::optional<Instance> TorServiceRepository::load() const {
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral(
        "SELECT id,socks_port,http_port,auto_start,options_json FROM tor_service WHERE singleton=1"))) {
        lastError_ = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next()) return std::nullopt;
    Instance service;
    service.id = QUuid(query.value(0).toString());
    service.name = QStringLiteral("Tor Service");
    service.coreType = CoreType::Tor;
    service.socksPort = static_cast<quint16>(query.value(1).toUInt());
    service.httpPort = static_cast<quint16>(query.value(2).toUInt());
    service.autoStart = query.value(3).toBool();
    service.optionsJson = query.value(4).toString();
    service.profileId = {};
    service.serverId = {};
    service.state = InstanceState::Stopped;
    if (service.id.isNull()) {
        lastError_ = QStringLiteral("Stored Tor service identifier is invalid.");
        return std::nullopt;
    }
    return service;
}

bool TorServiceRepository::save(const Instance& service) {
    if (!database_.isOpen() || service.id.isNull() || service.coreType != CoreType::Tor
        || service.socksPort == 0 || service.socksPort > 45535 || service.httpPort == 0
        || service.httpPort > 65535 || service.socksPort == service.httpPort
        || static_cast<quint32>(service.socksPort) + 20000 == service.httpPort
        || !service.profileId.isNull() || !service.serverId.isNull()) {
        lastError_ = QStringLiteral("Invalid Tor service identity, ports, or Instance-only references.");
        return false;
    }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "INSERT INTO tor_service(singleton,id,socks_port,http_port,auto_start,options_json,updated_at) "
        "VALUES(1,:id,:socks,:http,:auto,:options,CURRENT_TIMESTAMP) "
        "ON CONFLICT(singleton) DO UPDATE SET id=excluded.id,socks_port=excluded.socks_port,"
        "http_port=excluded.http_port,auto_start=excluded.auto_start,options_json=excluded.options_json,"
        "updated_at=CURRENT_TIMESTAMP"));
    query.bindValue(QStringLiteral(":id"), service.id.toString(QUuid::WithoutBraces));
    query.bindValue(QStringLiteral(":socks"), service.socksPort);
    query.bindValue(QStringLiteral(":http"), service.httpPort);
    query.bindValue(QStringLiteral(":auto"), service.autoStart ? 1 : 0);
    query.bindValue(QStringLiteral(":options"), service.optionsJson.isEmpty() ? QStringLiteral("{}") : service.optionsJson);
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        return false;
    }
    return true;
}

bool TorServiceRepository::remove() {
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral("DELETE FROM tor_service WHERE singleton=1"))) {
        lastError_ = query.lastError().text();
        return false;
    }
    return true;
}

} // namespace coredeck
