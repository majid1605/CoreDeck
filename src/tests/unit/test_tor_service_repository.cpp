#include "infrastructure/tor_service_repository.h"
#include <QTemporaryDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTest>

using namespace coredeck;

class TorServiceRepositoryTests final : public QObject {
    Q_OBJECT
private slots:
    void persistsSingletonIndependentlyFromInstances() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        const QString connectionName = QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(directory.filePath(QStringLiteral("tor.sqlite")));
            QVERIFY(database.open());
            TorServiceRepository repository(database);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            Instance service;
            service.id = QUuid::createUuid();
            service.name = QStringLiteral("Tor Service");
            service.coreType = CoreType::Tor;
            service.socksPort = 19050;
            service.httpPort = 19051;
            service.autoStart = true;
            service.optionsJson = QStringLiteral(R"({"bridges":["obfs4 192.0.2.1:443"]})");
            QVERIFY2(repository.save(service), qPrintable(repository.lastError()));
            const auto loaded = repository.load();
            QVERIFY(loaded.has_value());
            QCOMPARE(loaded->id, service.id);
            QCOMPARE(loaded->coreType, CoreType::Tor);
            QCOMPARE(loaded->socksPort, quint16(19050));
            QCOMPARE(loaded->httpPort, quint16(19051));
            QVERIFY(loaded->autoStart);
            QCOMPARE(loaded->optionsJson, service.optionsJson);

            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='tor_service'")));
            QVERIFY(query.next());
            QVERIFY(query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='instances'")));
            QVERIFY(!query.next());

            Instance updated = *loaded;
            updated.socksPort = 19060;
            updated.httpPort = 19061;
            updated.autoStart = false;
            QVERIFY2(repository.save(updated), qPrintable(repository.lastError()));
            QCOMPARE(repository.load()->socksPort, quint16(19060));
            QVERIFY(!repository.load()->autoStart);
            QVERIFY(repository.remove());
            QVERIFY(!repository.load().has_value());
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }

    void rejectsInvalidServiceShapes() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        const QString connectionName = QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(directory.filePath(QStringLiteral("tor-invalid.sqlite")));
            QVERIFY(database.open());
            TorServiceRepository repository(database);
            QVERIFY(repository.isOpen());
            Instance service; service.id = QUuid::createUuid(); service.name = QStringLiteral("Tor");
            service.coreType = CoreType::Tor; service.socksPort = 20000; service.httpPort = 20001;
            service.profileId = QUuid::createUuid();
            QVERIFY(!repository.save(service));
            service.profileId = {};
            service.httpPort = service.socksPort;
            QVERIFY(!repository.save(service));
            service.httpPort = 20001;
            service.coreType = CoreType::Xray;
            QVERIFY(!repository.save(service));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }
};
QTEST_GUILESS_MAIN(TorServiceRepositoryTests)
#include "test_tor_service_repository.moc"
