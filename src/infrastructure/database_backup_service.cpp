#include "infrastructure/database_backup_service.h"
#include "infrastructure/secret_box.h"

#include <QDir>
#include <QDirIterator>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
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

    QSqlQuery snapshot(database);
    snapshot.prepare(QStringLiteral("VACUUM INTO :destination"));
    snapshot.bindValue(QStringLiteral(":destination"), targetInfo.absoluteFilePath());
    if (!snapshot.exec()) {
        setError(error, QStringLiteral("SQLite snapshot failed: %1").arg(snapshot.lastError().text()));
        QFile::remove(targetInfo.absoluteFilePath());
        return false;
    }
    snapshot.finish();

    if (!verifySnapshot(targetInfo.absoluteFilePath(), error)) {
        QFile::remove(targetInfo.absoluteFilePath());
        return false;
    }
    if (!QFile::setPermissions(targetInfo.absoluteFilePath(),
            QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        setError(error, QStringLiteral("Cannot restrict backup database permissions to the current user."));
        QFile::remove(targetInfo.absoluteFilePath());
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool DatabaseBackupService::hasEncryptedCredentialRows(const QString& path, bool* contains, QString* error)
{
    if (contains) *contains = false;
    const QString connectionName = QStringLiteral("coredeck-backup-credential-scan-")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    bool ok = false;
    QString failure;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(QFileInfo(path).absoluteFilePath());
        database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!database.open()) {
            failure = QStringLiteral("Cannot open backup database for credential inspection: %1").arg(database.lastError().text());
        } else {
            QSqlQuery query(database);
            query.prepare(QStringLiteral("SELECT settings_json FROM servers WHERE trim(settings_json) LIKE :prefix LIMIT 1"));
            query.bindValue(QStringLiteral(":prefix"), QStringLiteral("enc:%"));
            if (!query.exec()) {
                failure = QStringLiteral("Cannot inspect encrypted credentials in backup: %1").arg(query.lastError().text());
            } else {
                if (contains) *contains = query.next();
                ok = true;
            }
            query.finish();
            database.close();
        }
        database = QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(connectionName);
    if (!ok) {
        setError(error, failure);
        return false;
    }
    if (error) error->clear();
    return true;
}

bool DatabaseBackupService::verifyCredentialKeyForRestore(const QString& path,
                                                           const QByteArray& key,
                                                           QString* error)
{
    if (key.size() != 32) {
        setError(error, QStringLiteral("A valid 32-byte OS credential key is required to verify this backup."));
        return false;
    }
    const QString connectionName = QStringLiteral("coredeck-backup-credential-verify-")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    bool verified = false;
    QString failure;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(QFileInfo(path).absoluteFilePath());
        database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!database.open()) {
            failure = QStringLiteral("Cannot open backup database for credential verification: %1").arg(database.lastError().text());
        } else {
            QSqlQuery query(database);
            query.prepare(QStringLiteral("SELECT settings_json FROM servers WHERE trim(settings_json) LIKE :prefix LIMIT 1"));
            query.bindValue(QStringLiteral(":prefix"), QStringLiteral("enc:%"));
            if (!query.exec()) {
                failure = QStringLiteral("Cannot read encrypted credentials from backup: %1").arg(query.lastError().text());
            } else if (!query.next()) {
                verified = true;
            } else {
                SecretBox box(key);
                QString openError;
                const QString opened = box.open(query.value(0).toString(), &openError);
                verified = openError.isEmpty() && !opened.isNull();
                if (!verified) {
                    failure = QStringLiteral("This backup contains encrypted server credentials that this machine cannot decrypt. Its key does not match, the encrypted data may be corrupted, or the envelope version may be unsupported. Restoring would leave every server unreadable. Cause: %1. Restore on the machine (or user account) the backup was taken from, or export the servers in clear text first.").arg(openError);
                }
            }
            query.finish();
            database.close();
        }
        database = QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(connectionName);
    if (!verified) {
        setError(error, failure.isEmpty()
            ? QStringLiteral("The backup credential key could not be verified.") : failure);
        return false;
    }
    if (error) error->clear();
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

namespace {
bool copyDirectoryTree(const QString& sourcePath, const QString& destinationPath, QString* error)
{
    const QDir source(sourcePath);
    if (!source.exists())
        return true;
    if (!QDir().mkpath(destinationPath) ||
        !QFile::setPermissions(destinationPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        setError(error, QStringLiteral("Cannot create a private companion directory: %1").arg(destinationPath));
        return false;
    }

    QDirIterator iterator(sourcePath, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        const QString sourceFile = iterator.next();
        const QFileInfo sourceInfo(sourceFile);
        if (sourceInfo.isSymLink())
            continue;
        const QString fileName = sourceInfo.fileName().toLower();
        // Tor creates this cookie for local ControlPort authentication. It is
        // ephemeral and must be regenerated, never copied into a backup.
        if (fileName == QStringLiteral("control_auth_cookie") ||
            fileName == QStringLiteral("control_auth_cookie.new") ||
            fileName.startsWith(QStringLiteral("control_auth_cookie.")) ||
            fileName == QStringLiteral("control.authcookie"))
            continue;
        const QString relative = source.relativeFilePath(sourceFile);
        const QString destinationFile = QDir(destinationPath).filePath(relative);
        const QString destinationDirectory = QFileInfo(destinationFile).absolutePath();
        if (!QDir().mkpath(destinationDirectory) ||
            !QFile::setPermissions(destinationDirectory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
            setError(error, QStringLiteral("Cannot create private companion file directory."));
            return false;
        }
        QFileDevice::Permissions privatePermissions =
            QFileDevice::ReadOwner | QFileDevice::WriteOwner;
        if (sourceInfo.isExecutable())
            privatePermissions |= QFileDevice::ExeOwner;
        if (!QFile::copy(sourceFile, destinationFile) ||
            !QFile::setPermissions(destinationFile, privatePermissions)) {
            setError(error, QStringLiteral("Cannot copy or secure companion file: %1").arg(relative));
            QFile::remove(destinationFile);
            return false;
        }
    }
    return true;
}

bool writeAtomically(const QString& path, const QByteArray& data, QString* error)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        setError(error, QStringLiteral("Cannot create settings directory."));
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit() ||
        !QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        setError(error, QStringLiteral("Cannot write or secure restored settings: %1").arg(file.errorString()));
        QFile::remove(path);
        return false;
    }
    return true;
}
}

bool DatabaseBackupService::createCompanionFiles(const QString& databaseBackupPath,
                                                  const QString& dataDirectory,
                                                  const QString& settingsFilePath,
                                                  QString* error)
{
    const QString companionPath = databaseBackupPath + QStringLiteral(".files");
    if (QDir(companionPath).exists() && !QDir(companionPath).removeRecursively()) {
        setError(error, QStringLiteral("Cannot replace existing backup companion directory."));
        return false;
    }
    if (!QDir().mkpath(companionPath) ||
        !QFile::setPermissions(companionPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        setError(error, QStringLiteral("Cannot create a private backup companion directory."));
        return false;
    }

    QJsonArray files;
    for (const QString& directoryName : {QStringLiteral("instances"), QStringLiteral("tor"), QStringLiteral("logs")}) {
        const QString source = QDir(dataDirectory).filePath(directoryName);
        if (!QDir(source).exists())
            continue;
        if (!copyDirectoryTree(source, QDir(companionPath).filePath(directoryName), error)) {
            QDir(companionPath).removeRecursively();
            return false;
        }
        files.append(directoryName);
    }

    if (QFileInfo::exists(settingsFilePath)) {
        const QString settingsDestination = QDir(companionPath).filePath(QStringLiteral("settings.ini"));
        if (!QFile::copy(settingsFilePath, settingsDestination) ||
            !QFile::setPermissions(settingsDestination, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
            setError(error, QStringLiteral("Cannot include private application settings in the backup."));
            QDir(companionPath).removeRecursively();
            return false;
        }
        files.append(QStringLiteral("settings.ini"));
    }

    QJsonObject manifest;
    manifest.insert(QStringLiteral("format"), QStringLiteral("CoreDeckBackupCompanions"));
    manifest.insert(QStringLiteral("version"), 1);
    manifest.insert(QStringLiteral("createdAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    manifest.insert(QStringLiteral("files"), files);
    manifest.insert(QStringLiteral("credentialEncryption"), QStringLiteral("os-keyring"));
    QSaveFile manifestFile(QDir(companionPath).filePath(QStringLiteral("manifest.json")));
    const QByteArray manifestBytes = QJsonDocument(manifest).toJson(QJsonDocument::Indented);
    if (!manifestFile.open(QIODevice::WriteOnly)
        || manifestFile.write(manifestBytes) != manifestBytes.size() || !manifestFile.commit()
        || !QFile::setPermissions(QDir(companionPath).filePath(QStringLiteral("manifest.json")),
            QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        setError(error, QStringLiteral("Cannot write backup companion manifest."));
        QDir(companionPath).removeRecursively();
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool DatabaseBackupService::restoreCompanionFiles(const QString& databaseBackupPath,
                                                   const QString& dataDirectory,
                                                   const QString& settingsFilePath,
                                                   QString* error)
{
    const QString companionPath = databaseBackupPath + QStringLiteral(".files");
    if (!QDir(companionPath).exists()) {
        if (error)
            error->clear();
        return true; // Backward compatibility with database-only backups.
    }

    QFile manifestFile(QDir(companionPath).filePath(QStringLiteral("manifest.json")));
    if (!manifestFile.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Backup companion manifest is missing."));
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument manifestDocument = QJsonDocument::fromJson(manifestFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !manifestDocument.isObject()) {
        setError(error, QStringLiteral("Backup companion manifest is invalid JSON."));
        return false;
    }
    const QJsonObject manifest = manifestDocument.object();
    if (manifest.value(QStringLiteral("format")).toString() != QStringLiteral("CoreDeckBackupCompanions")
        || manifest.value(QStringLiteral("version")).toInt() != 1) {
        setError(error, QStringLiteral("Unsupported backup companion format or version."));
        return false;
    }

    const QJsonValue filesValue = manifest.value(QStringLiteral("files"));
    if (!filesValue.isArray()) {
        setError(error, QStringLiteral("Backup companion manifest has no valid files list."));
        return false;
    }

    const QSet<QString> allowedFiles{
        QStringLiteral("instances"), QStringLiteral("tor"),
        QStringLiteral("logs"), QStringLiteral("settings.ini")
    };
    QSet<QString> included;
    for (const QJsonValue& value : filesValue.toArray()) {
        if (!value.isString()) {
            setError(error, QStringLiteral("Backup companion manifest contains a non-string entry."));
            return false;
        }
        const QString name = value.toString();
        if (!allowedFiles.contains(name) || included.contains(name)) {
            setError(error, QStringLiteral("Backup companion manifest contains an unknown or duplicate entry."));
            return false;
        }

        const QFileInfo entryInfo(QDir(companionPath).filePath(name));
        if (!entryInfo.exists() || entryInfo.isSymLink()
            || (name == QStringLiteral("settings.ini") ? !entryInfo.isFile() : !entryInfo.isDir())) {
            setError(error, QStringLiteral("Backup companion entry is missing or has an invalid type: %1").arg(name));
            return false;
        }
        included.insert(name);
    }

    const QString stagingRoot = QDir(dataDirectory).filePath(
        QStringLiteral(".coredeck-restore-") + QUuid::createUuid().toString(QUuid::WithoutBraces));
    const QString previousRoot = QDir(stagingRoot).filePath(QStringLiteral("previous"));
    if (!QDir().mkpath(stagingRoot)) {
        setError(error, QStringLiteral("Cannot create restore staging directory."));
        return false;
    }

    for (const QString& name : {QStringLiteral("instances"), QStringLiteral("tor"), QStringLiteral("logs")}) {
        if (included.contains(name)
            && !copyDirectoryTree(QDir(companionPath).filePath(name), QDir(stagingRoot).filePath(name), error)) {
            QDir(stagingRoot).removeRecursively();
            return false;
        }
    }
    if (included.contains(QStringLiteral("settings.ini"))
        && !QFile::copy(QDir(companionPath).filePath(QStringLiteral("settings.ini")),
                        QDir(stagingRoot).filePath(QStringLiteral("settings.ini")))) {
        setError(error, QStringLiteral("Cannot stage application settings from the backup."));
        QDir(stagingRoot).removeRecursively();
        return false;
    }

    QStringList changedDirectories;
    const auto rollbackDirectories = [&] {
        for (auto it = changedDirectories.crbegin(); it != changedDirectories.crend(); ++it) {
            const QString target = QDir(dataDirectory).filePath(*it);
            const QString previous = QDir(previousRoot).filePath(*it);
            if (QDir(target).exists())
                QDir(target).removeRecursively();
            if (QDir(previous).exists()) {
                QDir().mkpath(QFileInfo(target).absolutePath());
                QDir().rename(previous, target);
            }
        }
    };

    for (const QString& name : {QStringLiteral("instances"), QStringLiteral("tor"), QStringLiteral("logs")}) {
        const QString target = QDir(dataDirectory).filePath(name);
        const QString previous = QDir(previousRoot).filePath(name);
        if (QDir(target).exists()) {
            if (!QDir().mkpath(QFileInfo(previous).absolutePath()) || !QDir().rename(target, previous)) {
                rollbackDirectories();
                QDir(stagingRoot).removeRecursively();
                setError(error, QStringLiteral("Cannot stage current %1 data for replacement.").arg(name));
                return false;
            }
        }
        if (included.contains(name)) {
            const QString staged = QDir(stagingRoot).filePath(name);
            if (!QDir().rename(staged, target)) {
                if (QDir(previous).exists())
                    QDir().rename(previous, target);
                rollbackDirectories();
                QDir(stagingRoot).removeRecursively();
                setError(error, QStringLiteral("Cannot install restored %1 data.").arg(name));
                return false;
            }
        }
        changedDirectories.append(name);
    }

    bool settingsReplaced = false;
    const QString previousSettings = QDir(previousRoot).filePath(QStringLiteral("settings.ini"));
    if (included.contains(QStringLiteral("settings.ini"))) {
        const bool hadSettings = QFileInfo::exists(settingsFilePath);
        if (hadSettings) {
            QDir().mkpath(QFileInfo(previousSettings).absolutePath());
            if (!QFile::copy(settingsFilePath, previousSettings)) {
                rollbackDirectories();
                QDir(stagingRoot).removeRecursively();
                setError(error, QStringLiteral("Cannot preserve current application settings before restore."));
                return false;
            }
        }
        QFile restoredSettings(QDir(stagingRoot).filePath(QStringLiteral("settings.ini")));
        if (!restoredSettings.open(QIODevice::ReadOnly)
            || !writeAtomically(settingsFilePath, restoredSettings.readAll(), error)) {
            if (hadSettings) {
                QFile::remove(settingsFilePath);
                QFile::copy(previousSettings, settingsFilePath);
            } else {
                QFile::remove(settingsFilePath);
            }
            rollbackDirectories();
            QDir(stagingRoot).removeRecursively();
            return false;
        }
        settingsReplaced = true;
    }

    Q_UNUSED(settingsReplaced);
    QDir(stagingRoot).removeRecursively();
    if (error)
        error->clear();
    return true;
}

} // namespace coredeck
