#include "infrastructure/database_backup_service.h"
#include "infrastructure/database_connection.h"
#include "infrastructure/secret_box.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QJsonDocument>
#include <QJsonObject>

using namespace coredeck;

class DatabaseBackupServiceTests final : public QObject {
    Q_OBJECT

private slots:
    void createsConsistentSnapshotFromOpenDatabase()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString sourcePath = directory.filePath(QStringLiteral("source.sqlite"));
        const QString backupPath = directory.filePath(QStringLiteral("backup.sqlite"));

        DatabaseConnection source(sourcePath);
        QVERIFY2(source.isOpen(), qPrintable(source.lastError()));
        QSqlQuery query(source.database());
        QVERIFY(query.exec(QStringLiteral("CREATE TABLE sample(id INTEGER PRIMARY KEY, value TEXT NOT NULL)")));
        QVERIFY(query.exec(QStringLiteral("INSERT INTO sample(value) VALUES('persisted')")));

        QString error;
        QVERIFY2(DatabaseBackupService::createSnapshot(source.database(), backupPath, &error),
                 qPrintable(error));
        QVERIFY2(DatabaseBackupService::verifySnapshot(backupPath, &error), qPrintable(error));
#ifndef Q_OS_WIN
        const auto backupPermissions = QFile::permissions(backupPath);
        QVERIFY(!(backupPermissions & QFileDevice::ReadGroup));
        QVERIFY(!(backupPermissions & QFileDevice::ReadOther));
#endif

        const QString connectionName = QStringLiteral("backup-test-reader");
        {
            QSqlDatabase backup = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            backup.setDatabaseName(backupPath);
            QVERIFY(backup.open());
            QSqlQuery read(backup);
            QVERIFY(read.exec(QStringLiteral("SELECT value FROM sample")));
            QVERIFY(read.next());
            QCOMPARE(read.value(0).toString(), QStringLiteral("persisted"));
            backup.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }

    void snapshotDestinationContainingQuoteUsesBoundParameter()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString sourcePath = directory.filePath(QStringLiteral("source.sqlite"));
        const QString backupPath = directory.filePath(QStringLiteral("backup's/quoted.sqlite"));
        DatabaseConnection source(sourcePath);
        QVERIFY2(source.isOpen(), qPrintable(source.lastError()));
        QSqlQuery create(source.database());
        QVERIFY(create.exec(QStringLiteral("CREATE TABLE sample(value TEXT NOT NULL)")));
        QVERIFY(create.exec(QStringLiteral("INSERT INTO sample(value) VALUES('safe')")));

        QString error;
        QVERIFY2(DatabaseBackupService::createSnapshot(source.database(), backupPath, &error),
                 qPrintable(error));
        QVERIFY(QFileInfo::exists(backupPath));
        QVERIFY2(DatabaseBackupService::verifySnapshot(backupPath, &error), qPrintable(error));
    }

    void refusesToOverwriteExistingDestination()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        DatabaseConnection source(directory.filePath(QStringLiteral("source.sqlite")));
        QVERIFY2(source.isOpen(), qPrintable(source.lastError()));
        const QString destination = directory.filePath(QStringLiteral("existing.sqlite"));
        QFile existing(destination);
        QVERIFY(existing.open(QIODevice::WriteOnly));
        existing.write("keep");
        existing.close();

        QString error;
        QVERIFY(!DatabaseBackupService::createSnapshot(source.database(), destination, &error));
        QVERIFY(error.contains(QStringLiteral("already exists")));
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArray("keep"));
    }

    void backsUpAndRestoresApplicationFilesAndSettings()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString dataDirectory = directory.filePath(QStringLiteral("data"));
        const QString instanceDirectory = QDir(dataDirectory).filePath(QStringLiteral("instances/instance-1"));
        const QString logDirectory = QDir(dataDirectory).filePath(QStringLiteral("logs"));
        const QString torDirectory = QDir(dataDirectory).filePath(QStringLiteral("tor"));
        const QString secretsDirectory = QDir(dataDirectory).filePath(QStringLiteral("secrets"));
        QVERIFY(QDir().mkpath(instanceDirectory));
        QVERIFY(QDir().mkpath(logDirectory));
        QVERIFY(QDir().mkpath(torDirectory));
        QVERIFY(QDir().mkpath(secretsDirectory));

        const auto writeText = [](const QString& path, const QByteArray& value) {
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
                return false;
            return file.write(value) == value.size();
        };
        const QString configPath = QDir(instanceDirectory).filePath(QStringLiteral("config.json"));
        const QString logPath = QDir(logDirectory).filePath(QStringLiteral("app.log"));
        const QString settingsPath = directory.filePath(QStringLiteral("settings.ini"));
        const QString torBinaryPath = QDir(torDirectory).filePath(QStringLiteral("tor"));
        const QString torCookiePath = QDir(torDirectory).filePath(QStringLiteral("control_auth_cookie"));
        const QString warpSecretPath = QDir(secretsDirectory).filePath(QStringLiteral("warp-account.enc"));
        const QString backupPath = directory.filePath(QStringLiteral("bundle.sqlite"));
        QVERIFY(writeText(configPath, QByteArrayLiteral("{\"version\":1}")));
        QVERIFY(writeText(logPath, QByteArrayLiteral("before backup")));
        QVERIFY(writeText(torBinaryPath, QByteArrayLiteral("tor binary placeholder")));
        QVERIFY(QFile::setPermissions(torBinaryPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QVERIFY(writeText(torCookiePath, QByteArrayLiteral("ephemeral Tor control cookie")));
        QVERIFY(writeText(warpSecretPath, QByteArrayLiteral("encrypted WARP credentials")));
        QVERIFY(writeText(settingsPath, QByteArrayLiteral("[ui]\ntheme=dark")));

        QString error;
        QVERIFY2(DatabaseBackupService::createCompanionFiles(backupPath, dataDirectory, settingsPath, &error),
                 qPrintable(error));
        QFile manifestFile(backupPath + QStringLiteral(".files/manifest.json"));
        QVERIFY(manifestFile.open(QIODevice::ReadOnly));
        const QJsonDocument manifest = QJsonDocument::fromJson(manifestFile.readAll());
        QCOMPARE(manifest.object().value(QStringLiteral("credentialEncryption")).toString(),
                 QStringLiteral("os-keyring"));
        QVERIFY(!QFileInfo::exists(backupPath + QStringLiteral(".files/secrets")));
        QVERIFY(!QFileInfo::exists(backupPath + QStringLiteral(".files/tor/control_auth_cookie")));
#ifndef Q_OS_WIN
        QVERIFY(QFileInfo(backupPath + QStringLiteral(".files/tor/tor")).isExecutable());
#endif
        QVERIFY(writeText(configPath, QByteArrayLiteral("{\"version\":2}")));
        QVERIFY(writeText(logPath, QByteArrayLiteral("changed after backup")));
        QVERIFY(writeText(settingsPath, QByteArrayLiteral("[ui]\ntheme=light")));
        QVERIFY(writeText(QDir(instanceDirectory).filePath(QStringLiteral("new-file")), QByteArrayLiteral("remove me")));

        QVERIFY2(DatabaseBackupService::restoreCompanionFiles(backupPath, dataDirectory, settingsPath, &error),
                 qPrintable(error));
        QFile config(configPath);
        QVERIFY(config.open(QIODevice::ReadOnly));
        QCOMPARE(config.readAll(), QByteArrayLiteral("{\"version\":1}"));
        QFile log(logPath);
        QVERIFY(log.open(QIODevice::ReadOnly));
        QCOMPARE(log.readAll(), QByteArrayLiteral("before backup"));
        QFile settings(settingsPath);
        QVERIFY(settings.open(QIODevice::ReadOnly));
        QCOMPARE(settings.readAll(), QByteArrayLiteral("[ui]\ntheme=dark"));
        QVERIFY(!QFileInfo::exists(QDir(instanceDirectory).filePath(QStringLiteral("new-file"))));
    }

    void rejectsUnknownOrTraversalCompanionEntriesWithoutTouchingCurrentData()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString dataDirectory = directory.filePath(QStringLiteral("data"));
        const QString currentFilePath = QDir(dataDirectory).filePath(QStringLiteral("instances/current/config.json"));
        QVERIFY(QDir().mkpath(QFileInfo(currentFilePath).absolutePath()));
        QFile currentFile(currentFilePath);
        QVERIFY(currentFile.open(QIODevice::WriteOnly));
        const QByteArray currentContents = QByteArrayLiteral("keep-current");
        QCOMPARE(currentFile.write(currentContents), qint64(currentContents.size()));
        currentFile.close();

        const QString backupPath = directory.filePath(QStringLiteral("untrusted.sqlite"));
        const QString companionPath = backupPath + QStringLiteral(".files");
        QVERIFY(QDir().mkpath(companionPath));
        QFile manifest(QDir(companionPath).filePath(QStringLiteral("manifest.json")));
        QVERIFY(manifest.open(QIODevice::WriteOnly));
        const QByteArray manifestBytes = QByteArrayLiteral(
            "{\"format\":\"CoreDeckBackupCompanions\",\"version\":1,"
            "\"files\":[\"../../outside\"]}");
        QCOMPARE(manifest.write(manifestBytes), qint64(manifestBytes.size()));
        manifest.close();

        QString error;
        QVERIFY(!DatabaseBackupService::restoreCompanionFiles(
            backupPath, dataDirectory, directory.filePath(QStringLiteral("settings.ini")), &error));
        QVERIFY(error.contains(QStringLiteral("unknown or duplicate")));
        QVERIFY(currentFile.open(QIODevice::ReadOnly));
        QCOMPARE(currentFile.readAll(), QByteArrayLiteral("keep-current"));
    }

    void acceptsLegacyDatabaseOnlyBackup()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QString error;
        QVERIFY2(DatabaseBackupService::restoreCompanionFiles(
                     directory.filePath(QStringLiteral("legacy.sqlite")),
                     directory.path(), directory.filePath(QStringLiteral("settings.ini")), &error),
                 qPrintable(error));
    }

    void restoreCredentialCheckAcceptsMatchingKeyAndRejectsWrongKey()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString backupPath = directory.filePath(QStringLiteral("encrypted-backup.sqlite"));
        const QString connectionName = QStringLiteral("backup-credential-test");
        QByteArray key(32, '\0');
        for (int i = 0; i < key.size(); ++i)
            key[i] = static_cast<char>(0x41 + i);
        const SecretBox box(key);
        QString sealError;
        const QString sealed = box.seal(QStringLiteral(R"({"password":"backup-secret"})"), &sealError);
        QVERIFY2(!sealed.isEmpty(), qPrintable(sealError));
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(backupPath);
            QVERIFY(database.open());
            QSqlQuery create(database);
            QVERIFY(create.exec(QStringLiteral("CREATE TABLE servers(settings_json TEXT NOT NULL)")));
            QSqlQuery insert(database);
            insert.prepare(QStringLiteral("INSERT INTO servers(settings_json) VALUES(:settings)"));
            insert.bindValue(QStringLiteral(":settings"), sealed);
            QVERIFY(insert.exec());
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        bool containsEncrypted = false;
        QString error;
        QVERIFY2(DatabaseBackupService::hasEncryptedCredentialRows(backupPath, &containsEncrypted, &error),
                 qPrintable(error));
        QVERIFY(containsEncrypted);
        QVERIFY2(DatabaseBackupService::verifyCredentialKeyForRestore(backupPath, key, &error),
                 qPrintable(error));

        QByteArray wrongKey = key;
        wrongKey[0] = static_cast<char>(wrongKey[0] ^ 0x01);
        QVERIFY(!DatabaseBackupService::verifyCredentialKeyForRestore(backupPath, wrongKey, &error));
        QVERIFY(error.contains(QStringLiteral("does not match")));
        QVERIFY(error.contains(QStringLiteral("Restore on the machine")));
    }

    void restoreCredentialCheckRejectsUnknownEncryptedEnvelopeVersions()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString backupPath = directory.filePath(QStringLiteral("unknown-envelope-backup.sqlite"));
        const QString connectionName = QStringLiteral("backup-unknown-envelope-test");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(backupPath);
            QVERIFY(database.open());
            QSqlQuery create(database);
            QVERIFY(create.exec(QStringLiteral("CREATE TABLE servers(settings_json TEXT NOT NULL)")));
            QSqlQuery insert(database);
            insert.prepare(QStringLiteral("INSERT INTO servers(settings_json) VALUES(:settings)"));
            insert.bindValue(QStringLiteral(":settings"), QStringLiteral("  ENC:v2:future-format"));
            QVERIFY(insert.exec());
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        bool containsEncrypted = false;
        QString error;
        QVERIFY2(DatabaseBackupService::hasEncryptedCredentialRows(backupPath, &containsEncrypted, &error),
                 qPrintable(error));
        QVERIFY(containsEncrypted);

        const QByteArray key(32, 'k');
        QVERIFY(!DatabaseBackupService::verifyCredentialKeyForRestore(backupPath, key, &error));
        QVERIFY(error.contains(QStringLiteral("unsupported encrypted credential envelope version"), Qt::CaseInsensitive));
        QVERIFY(error.contains(QStringLiteral("Restore on the machine")));
    }

    void unencryptedBackupDoesNotRequireCredentialKey()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString backupPath = directory.filePath(QStringLiteral("legacy-backup.sqlite"));
        const QString connectionName = QStringLiteral("backup-legacy-test");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(backupPath);
            QVERIFY(database.open());
            QSqlQuery create(database);
            QVERIFY(create.exec(QStringLiteral("CREATE TABLE servers(settings_json TEXT NOT NULL)")));
            QSqlQuery insert(database);
            QVERIFY(insert.exec(QStringLiteral("INSERT INTO servers(settings_json) VALUES('{}')")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
        bool containsEncrypted = true;
        QString error;
        QVERIFY2(DatabaseBackupService::hasEncryptedCredentialRows(backupPath, &containsEncrypted, &error),
                 qPrintable(error));
        QVERIFY(!containsEncrypted);
    }

    void rejectsCorruptSnapshot()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString corruptPath = directory.filePath(QStringLiteral("corrupt.sqlite"));
        QFile corrupt(corruptPath);
        QVERIFY(corrupt.open(QIODevice::WriteOnly));
        corrupt.write("not a sqlite database");
        corrupt.close();

        QString error;
        QVERIFY(!DatabaseBackupService::verifySnapshot(corruptPath, &error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(DatabaseBackupServiceTests)
#include "test_database_backup_service.moc"
