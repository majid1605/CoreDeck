#include "infrastructure/instance_repository.h"
#include <QTemporaryDir>
#include <QTest>
using namespace coredeck;

class InstanceRepositoryTests final : public QObject {
    Q_OBJECT
private slots:
    void createsDatabaseAndPersistsInstance() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("coredeck.sqlite"));
        QUuid id;
        {
            InstanceRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.lastError()));
            Instance item; item.name = QStringLiteral("Default");
            item.socksPort = 12080; item.httpPort = 12081; id = item.id;
            QVERIFY2(repository.save(item), qPrintable(repository.lastError()));
            QCOMPARE(repository.all().size(), 1);
            const auto loaded = repository.find(id);
            QVERIFY(loaded.has_value());
            QCOMPARE(loaded->name, QStringLiteral("Default"));
            QCOMPARE(loaded->coreType, CoreType::Xray);
        }
        {
            InstanceRepository reopened(path);
            QVERIFY2(reopened.isOpen(), qPrintable(reopened.lastError()));
            const auto loaded = reopened.find(id);
            QVERIFY(loaded.has_value());
            QCOMPARE(loaded->socksPort, quint16(12080));
            QCOMPARE(loaded->httpPort, quint16(12081));
        }
    }
    void rejectsDuplicateName() {
        QTemporaryDir directory;
        InstanceRepository repository(directory.filePath(QStringLiteral("db.sqlite")));
        QVERIFY(repository.isOpen());
        Instance one; one.name = QStringLiteral("Office");
        Instance two; two.name = QStringLiteral("office");
        QVERIFY(repository.save(one)); QVERIFY(!repository.save(two));
    }
    void rejectsPortCollisionAcrossSocksAndHttp() {
        QTemporaryDir directory;
        InstanceRepository repository(directory.filePath(QStringLiteral("db.sqlite")));
        QVERIFY(repository.isOpen());
        Instance one; one.name = QStringLiteral("One");
        Instance two; two.name = QStringLiteral("Two");
        two.socksPort = one.httpPort; two.httpPort = 13000;
        QVERIFY(repository.save(one)); QVERIFY(!repository.save(two));
    }
    void persistsSettingsAndResetsStaleRuntimeState() {
        QTemporaryDir directory;
        InstanceRepository repository(directory.filePath(QStringLiteral("db.sqlite")));
        QVERIFY(repository.isOpen());
        Instance item; item.name = QStringLiteral("Runtime");
        item.state = InstanceState::Running;
        QVERIFY(repository.save(item));
        QVERIFY(repository.setSetting(QStringLiteral("last_active_instance"), item.id.toString()));
        QCOMPARE(repository.setting(QStringLiteral("last_active_instance")), item.id.toString());
        QVERIFY(repository.resetTransientStates());
        const auto loaded = repository.find(item.id);
        QVERIFY(loaded.has_value());
        QCOMPARE(loaded->state, InstanceState::Stopped);
    }
    void deletesExistingInstance() {
        QTemporaryDir directory;
        InstanceRepository repository(directory.filePath(QStringLiteral("db.sqlite")));
        QVERIFY(repository.isOpen());
        Instance item; item.name = QStringLiteral("Temporary");
        QVERIFY(repository.save(item)); QVERIFY(repository.remove(item.id));
        QVERIFY(!repository.find(item.id).has_value()); QVERIFY(!repository.remove(item.id));
    }
};
QTEST_GUILESS_MAIN(InstanceRepositoryTests)
#include "test_instance_repository.moc"
