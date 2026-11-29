#include "application/instance_registry.h"
#include <QTest>
using namespace coredeck;

class InstanceRegistryTests final : public QObject {
    Q_OBJECT
private slots:
    void addsValidInstance() {
        InstanceRegistry registry;
        Instance item; item.name = QStringLiteral("Default");
        QString error;
        QVERIFY2(registry.add(item, &error), qPrintable(error));
        QCOMPARE(registry.all().size(), 1);
        QCOMPARE(registry.all().first().name, QStringLiteral("Default"));
    }
    void rejectsDuplicateNameCaseInsensitively() {
        InstanceRegistry registry;
        Instance first; first.name = QStringLiteral("Work");
        QVERIFY(registry.add(first));
        Instance second; second.name = QStringLiteral("work");
        QVERIFY(!registry.add(second));
        QCOMPARE(registry.all().size(), 1);
    }
    void rejectsOverlappingPorts() {
        InstanceRegistry registry;
        Instance first; first.name = QStringLiteral("One");
        QVERIFY(registry.add(first));
        Instance second; second.name = QStringLiteral("Two");
        second.socksPort = first.httpPort;
        second.httpPort = static_cast<quint16>(first.httpPort + 1);
        QVERIFY(!registry.add(second));
    }
    void refusesToRemoveRunningInstance() {
        InstanceRegistry registry;
        Instance item; item.name = QStringLiteral("Active");
        QVERIFY(registry.add(item));
        QVERIFY(registry.setState(item.id, InstanceState::Running));
        QVERIFY(!registry.remove(item.id));
        QCOMPARE(registry.all().size(), 1);
    }
    void removesStoppedInstance() {
        InstanceRegistry registry;
        Instance item; item.name = QStringLiteral("Temporary");
        QVERIFY(registry.add(item));
        QVERIFY(registry.remove(item.id));
        QVERIFY(registry.all().isEmpty());
    }
};
QTEST_GUILESS_MAIN(InstanceRegistryTests)
#include "test_instance_registry.moc"
