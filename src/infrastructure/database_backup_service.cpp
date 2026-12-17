#include "infrastructure/database_backup_service.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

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
    snapshot.finish();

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
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile() || info.size() == 0) {
        setError(error, QStringLiteral("Backup file does not exist or is empty."));
        return false;
    }

    const QString connectionName = QStringLiteral("coredeck-backup-verify-")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    bool valid = false;
    QString failure;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(info.absoluteFilePath());
        database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!database.open()) {
            failure = QStringLiteral("Cannot open backup database: %1").arg(database.lastError().text());
        } else {
            {
                QSqlQuery integrity(database);
                if (!integrity.exec(QStringLiteral("PRAGMA integrity_check")) || !integrity.next()) {
                    failure = QStringLiteral("Backup database integrity check failed: %1")
                        .arg(integrity.lastError().text());
                } else if (integrity.value(0).toString().compare(QStringLiteral("ok"), Qt::CaseInsensitive) != 0) {
                    failure = QStringLiteral("Backup database integrity check failed: %1")
                        .arg(integrity.value(0).toString());
                } else {
                    valid = true;
                }
            }
            database.close();
        }
        database = QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(connectionName);

    if (!valid) {
        setError(error, failure.isEmpty() ? QStringLiteral("Backup database is invalid.") : failure);
        return false;
    }
    if (error)
        error->clear();
    return true;
}

} // namespace coredeck
