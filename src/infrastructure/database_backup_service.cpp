#include "infrastructure/database_backup_service.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QUuid>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace coredeck {
namespace {
void setError(QString* target, const QString& message)
{
    if (target)
        *target = message;
}
}

bool DatabaseBackupService::createSnapshot(const QSqlDatabase& database,
                                           const QString& destination,
                                           QString* error)
{
    if (!database.isValid() || !database.isOpen()) {
        setError(error, QStringLiteral("The source database is not open."));
        return false;
    }

    const QFileInfo targetInfo(destination);
    if (destination.trimmed().isEmpty() || targetInfo.exists()) {
        setError(error, QStringLiteral("The backup destination is empty or already exists."));
        return false;
    }
    if (!QDir().mkpath(targetInfo.absolutePath())) {
        setError(error, QStringLiteral("Cannot create the backup directory."));
        return false;
    }

    QString escapedPath = targetInfo.absoluteFilePath();
    escapedPath.replace(QLatin1Char('\''), QStringLiteral("''"));
    QSqlQuery snapshot(database);
    if (!snapshot.exec(QStringLiteral("VACUUM INTO '%1'").arg(escapedPath))) {
        setError(error, QStringLiteral("SQLite snapshot failed: %1").arg(snapshot.lastError().text()));
        QFile::remove(targetInfo.absoluteFilePath());
        return false;
    }

    if (!verifySnapshot(targetInfo.absoluteFilePath(), error)) {
        QFile::remove(targetInfo.absoluteFilePath());
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool DatabaseBackupService::verifySnapshot(const QString& path, QString* error)
{
    if (!QFileInfo::exists(path) || QFileInfo(path).size() == 0) {
        setError(error, QStringLiteral("Backup file does not exist or is empty."));
        return false;
    }

    const QString connectionName = QStringLiteral("coredeck-backup-verify-")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(path);
        database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!database.open()) {
            setError(error, QStringLiteral("Cannot open backup database: %1").arg(database.lastError().text()));
            database = QSqlDatabase();
            QSqlDatabase::removeDatabase(connectionName);
            return false;
        }

        QSqlQuery integrity(database);
        if (!integrity.exec(QStringLiteral("PRAGMA integrity_check")) || !integrity.next()
            || integrity.value(0).toString().compare(QStringLiteral("ok"), Qt::CaseInsensitive) != 0) {
            setError(error, QStringLiteral("Backup database integrity check failed: %1")
                .arg(integrity.lastError().text()));
            database.close();
            database = QSqlDatabase();
            QSqlDatabase::removeDatabase(connectionName);
            return false;
        }
        database.close();
        database = QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(connectionName);
    if (error)
        error->clear();
    return true;
}

} // namespace coredeck
