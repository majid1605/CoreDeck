#include "infrastructure/storage_paths.h"
#include "infrastructure/instance_repository.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QSettings>
#include <QCoreApplication>
#include <QtTest>

class StoragePathsTest final : public QObject {
    Q_OBJECT

private slots:
    void usesExplicitPortableDataDirectory() {
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        qputenv("COREDECK_PORTABLE_DATA_DIR", temporary.path().toUtf8());

        QCOMPARE(coredeck::StoragePaths::dataDirectory(), QDir::cleanPath(temporary.path()));
        QVERIFY(coredeck::StoragePaths::isPortableMode());

        const QUuid instanceId = QUuid::createUuid();
        const QString instancePath = coredeck::StoragePaths::instanceDirectory(instanceId);
        QVERIFY(QFileInfo::exists(instancePath));
        QCOMPARE(QFileInfo(instancePath).fileName(), instanceId.toString(QUuid::WithoutBraces));

        qunsetenv("COREDECK_PORTABLE_DATA_DIR");
    }

    void storesSettingsUnderPortableDataRoot() {
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        qputenv("COREDECK_PORTABLE_DATA_DIR", temporary.path().toUtf8());
        QCoreApplication::setOrganizationName(QStringLiteral("CoreDeckStorageTests"));
        QCoreApplication::setApplicationName(QStringLiteral("StoragePathsTest"));
        coredeck::StoragePaths::configureSettings();

        QSettings settings;
        settings.setValue(QStringLiteral("portable/value"), QStringLiteral("persisted"));
        settings.sync();
        QCOMPARE(settings.status(), QSettings::NoError);
        QVERIFY(QFileInfo(settings.fileName()).absoluteFilePath().startsWith(
            QDir(temporary.path()).absolutePath()));
        settings.clear();
        qunsetenv("COREDECK_PORTABLE_DATA_DIR");
    }

    void isolatesFirstRunPortableDataRoots(){
        QTemporaryDir firstRoot,secondRoot;QVERIFY(firstRoot.isValid());QVERIFY(secondRoot.isValid());
        qputenv("COREDECK_PORTABLE_DATA_DIR",firstRoot.path().toUtf8());
        const QString first=coredeck::StoragePaths::dataDirectory();
        {
            coredeck::InstanceRepository repository(QDir(first).filePath(QStringLiteral("coredeck.sqlite")));
            QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            coredeck::Instance instance;instance.name=QStringLiteral("First installation");QVERIFY(repository.save(instance));
        }
        qputenv("COREDECK_PORTABLE_DATA_DIR",secondRoot.path().toUtf8());
        const QString second=coredeck::StoragePaths::dataDirectory();
        {
            coredeck::InstanceRepository repository(QDir(second).filePath(QStringLiteral("coredeck.sqlite")));
            QVERIFY2(repository.isOpen(),qPrintable(repository.lastError()));
            QVERIFY(repository.all().isEmpty());
        }
        QVERIFY(first!=second);QVERIFY(QFileInfo::exists(QDir(first).filePath(QStringLiteral("coredeck.sqlite"))));
        QVERIFY(QFileInfo::exists(QDir(second).filePath(QStringLiteral("coredeck.sqlite"))));
        qunsetenv("COREDECK_PORTABLE_DATA_DIR");
    }

    void rejectsNullInstanceId() {
        QCOMPARE(coredeck::StoragePaths::instanceDirectory(QUuid()), QString());
    }
};

QTEST_GUILESS_MAIN(StoragePathsTest)
#include "test_storage_paths.moc"
