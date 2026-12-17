#include "infrastructure/database_backup_service.h"
#include "infrastructure/database_connection.h"

#include <QFile>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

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
