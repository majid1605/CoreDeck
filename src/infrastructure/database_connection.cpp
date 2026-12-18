#include "infrastructure/database_connection.h"
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>
namespace coredeck {
DatabaseConnection::DatabaseConnection(const QString& databasePath)
 : connectionName_(QStringLiteral("coredeck-") + QUuid::createUuid().toString(QUuid::WithoutBraces)) {
 database_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
 database_.setDatabaseName(databasePath);
 if (!database_.open()) { lastError_ = database_.lastError().text(); return; }
 QSqlQuery query(database_);
 const QStringList pragmas{
  QStringLiteral("PRAGMA foreign_keys = ON"),
  QStringLiteral("PRAGMA journal_mode = WAL"),
  QStringLiteral("PRAGMA synchronous = NORMAL"),
  QStringLiteral("PRAGMA busy_timeout = 5000")
 };
 for (const auto& pragma : pragmas) {
  if (!query.exec(pragma)) { lastError_ = query.lastError().text(); database_.close(); return; }
 }
}
DatabaseConnection::~DatabaseConnection() {
 if (database_.isValid()) database_.close();
 database_ = QSqlDatabase();
 if (!connectionName_.isEmpty()) QSqlDatabase::removeDatabase(connectionName_);
}
bool DatabaseConnection::isOpen() const noexcept { return database_.isOpen(); }
QString DatabaseConnection::lastError() const { return lastError_; }
QSqlDatabase DatabaseConnection::database() const { return database_; }
} // namespace coredeck
