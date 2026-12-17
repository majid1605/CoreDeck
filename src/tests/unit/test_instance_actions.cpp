#include "application/instance_actions.h"

#include <QtTest>

class InstanceActionTests final : public QObject {
    Q_OBJECT
private slots:
    void stoppedInstanceActions() {
        using namespace coredeck;
        QVERIFY(instanceActions::canStart(InstanceState::Stopped));
        QVERIFY(!instanceActions::canStop(InstanceState::Stopped));
        QVERIFY(instanceActions::canRestart(InstanceState::Stopped));
    }

    void startingInstanceActions() {
        using namespace coredeck;
        QVERIFY(!instanceActions::canStart(InstanceState::Starting));
        QVERIFY(instanceActions::canStop(InstanceState::Starting));
        QVERIFY(!instanceActions::canRestart(InstanceState::Starting));
    }

    void runningInstanceActions() {
        using namespace coredeck;
        QVERIFY(!instanceActions::canStart(InstanceState::Running));
        QVERIFY(instanceActions::canStop(InstanceState::Running));
        QVERIFY(instanceActions::canRestart(InstanceState::Running));
    }

    void stoppingInstanceActions() {
        using namespace coredeck;
        QVERIFY(!instanceActions::canStart(InstanceState::Stopping));
        QVERIFY(!instanceActions::canStop(InstanceState::Stopping));
        QVERIFY(!instanceActions::canRestart(InstanceState::Stopping));
    }

    void failedInstanceActions() {
        using namespace coredeck;
        QVERIFY(instanceActions::canStart(InstanceState::Failed));
        QVERIFY(!instanceActions::canStop(InstanceState::Failed));
        QVERIFY(instanceActions::canRestart(InstanceState::Failed));
    }
};

QTEST_GUILESS_MAIN(InstanceActionTests)
#include "test_instance_actions.moc"
