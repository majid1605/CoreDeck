#include "infrastructure/tor_service_repository.h"
#include <QTemporaryDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTest>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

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
            TorService service;
            service.id = QUuid::createUuid();
            service.socksPort = 19050;
            service.httpPort = 19051;
            service.autoStart = true;
            service.optionsJson = QStringLiteral(R"({"bridges":["obfs4 192.0.2.1:443"]})");
            QVERIFY2(repository.save(service), qPrintable(repository.lastError()));
            const auto loaded = repository.load();
            QVERIFY(loaded.has_value());
            QCOMPARE(loaded->id, service.id);
            QCOMPARE(loaded->socksPort, quint16(19050));
            QCOMPARE(loaded->httpPort, quint16(19051));
            QVERIFY(loaded->autoStart);
            QCOMPARE(loaded->optionsJson, service.optionsJson);

            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='tor_service'")));
            QVERIFY(query.next());
            QVERIFY(query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='instances'")));
            QVERIFY(!query.next());

            TorService updated = *loaded;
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

    void persistsBridgeScanHistoryResultsAndUnknownOptions() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        const QString connectionName = QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(directory.filePath(QStringLiteral("tor-bridge-state.sqlite")));
            QVERIFY(database.open());
            TorServiceRepository repository(database);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            TorService service;
            service.id = QUuid::createUuid();
            service.socksPort = 19150;
            service.httpPort = 19151;
            service.optionsJson = QStringLiteral(R"({
                "bridges":["obfs4 198.51.100.10:443 FINGERPRINT cert=abc"],
                "bridgeTestResults":[{
                    "line":"obfs4 198.51.100.10:443 FINGERPRINT cert=abc",
                    "transport":"obfs4","tested":true,"reachable":true,
                    "latencyMs":84,"testMethod":"Bridge TCP","status":"Reachable"
                }],
                "bridgeScanHistory":[{
                    "timestamp":1765900000000,"total":1,"reachable":1,
                    "cancelled":false,"source":"manual"
                }],
                "futureBridgeOption":{"retain":"opaque-value"}
            })");
            QVERIFY2(repository.save(service), qPrintable(repository.lastError()));
            const auto loaded = repository.load();
            QVERIFY(loaded.has_value());
            const QJsonDocument options = QJsonDocument::fromJson(loaded->optionsJson.toUtf8());
            QVERIFY(options.isObject());
            const QJsonObject root = options.object();
            QCOMPARE(root.value(QStringLiteral("bridges")).toArray().size(), 1);
            const QJsonObject result = root.value(QStringLiteral("bridgeTestResults")).toArray().first().toObject();
            QVERIFY(result.value(QStringLiteral("tested")).toBool());
            QVERIFY(result.value(QStringLiteral("reachable")).toBool());
            QCOMPARE(result.value(QStringLiteral("latencyMs")).toInt(), 84);
            QCOMPARE(result.value(QStringLiteral("testMethod")).toString(), QStringLiteral("Bridge TCP"));
            const QJsonObject history = root.value(QStringLiteral("bridgeScanHistory")).toArray().first().toObject();
            QCOMPARE(history.value(QStringLiteral("total")).toInt(), 1);
            QCOMPARE(history.value(QStringLiteral("reachable")).toInt(), 1);
            QCOMPARE(root.value(QStringLiteral("futureBridgeOption")).toObject()
                         .value(QStringLiteral("retain")).toString(), QStringLiteral("opaque-value"));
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
            TorService service; service.id = QUuid::createUuid();
            service.socksPort = 20000; service.httpPort = 20001;
            service.httpPort = service.socksPort;
            QVERIFY(!repository.save(service));
            service.httpPort = 20001;
            service.socksPort = 0;
            QVERIFY(!repository.save(service));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }
};
QTEST_GUILESS_MAIN(TorServiceRepositoryTests)
#include "test_tor_service_repository.moc"
